/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * IEEE-754 soft-float for the Micropolis 3DO port. See softfp.h.
 *
 * Strict C89. Every intermediate is an unsigned long holding at most 32
 * bits (values are masked with M32 wherever a result could exceed 32 bits
 * on a host with a wider long). The algorithms follow the classic
 * structure: unpack, align, operate with guard bits and a sticky bit,
 * then round to nearest even and pack. Division is exact restoring long
 * division, so no correction step is needed.
 *
 * DERIVATIVE WORK NOTICE: this file is a derivative work of the Berkeley
 * SoftFloat IEEE Floating-Point Arithmetic Package by John R. Hauser. Its
 * round-and-pack structure, significand alignments, exponent offsets and
 * rounding constants follow SoftFloat Release 2 (the same algorithms are
 * in Release 3e). It was written for this project in C89 on 32-bit words,
 * and no SoftFloat source is included. Both releases' notices are in
 * platform/softfp/SOFTFLOAT-NOTICES. As Release 2 requires, its notice
 * follows:
 *
 *
 * This C source file is part of the Berkeley SoftFloat IEEE Floating-Point
 * Arithmetic Package, Release 2c, by John R. Hauser.
 *
 * THIS SOFTWARE IS DISTRIBUTED AS IS, FOR FREE.  Although reasonable effort has
 * been made to avoid it, THIS SOFTWARE MAY CONTAIN FAULTS THAT WILL AT TIMES
 * RESULT IN INCORRECT BEHAVIOR.  USE OF THIS SOFTWARE IS RESTRICTED TO PERSONS
 * AND ORGANIZATIONS WHO CAN AND WILL TOLERATE ALL LOSSES, COSTS, OR OTHER
 * PROBLEMS THEY INCUR DUE TO THE SOFTWARE WITHOUT RECOMPENSE FROM JOHN HAUSER OR
 * THE INTERNATIONAL COMPUTER SCIENCE INSTITUTE, AND WHO FURTHERMORE EFFECTIVELY
 * INDEMNIFY JOHN HAUSER AND THE INTERNATIONAL COMPUTER SCIENCE INSTITUTE
 * (possibly via similar legal notice) AGAINST ALL LOSSES, COSTS, OR OTHER
 * PROBLEMS INCURRED BY THEIR CUSTOMERS AND CLIENTS DUE TO THE SOFTWARE, OR
 * INCURRED BY ANYONE DUE TO A DERIVATIVE WORK THEY CREATE USING ANY PART OF THE
 * SOFTWARE.
 *
 * Derivative works require also that (1) the source code for the derivative work
 * includes prominent notice that the work is derivative, and (2) the source code
 * includes prominent notice of these three paragraphs for those parts of this
 * code that are retained.
 */

#include "softfp.h"

/* Static assert: unsigned long is exactly 32 bits on both targets
   (CLAUDE.md). The M32 masks would also keep wider longs correct. */
typedef char sf_assert_long_32[(sizeof(unsigned long) * 8 == 32) ? 1 : -1];

#define M32 0xFFFFFFFFUL

/* ---- 64-bit unsigned arithmetic on two 32-bit words ------------------- */

typedef struct U64 {
  unsigned long hi, lo;
} U64;

static U64 u64(unsigned long hi, unsigned long lo)
{
  U64 r;
  r.hi = hi & M32;
  r.lo = lo & M32;
  return r;
}

static U64 add64(U64 a, U64 b)
{
  U64 r;
  r.lo = (a.lo + b.lo) & M32;
  r.hi = (a.hi + b.hi + (r.lo < a.lo ? 1UL : 0UL)) & M32;
  return r;
}

static U64 sub64(U64 a, U64 b)
{
  U64 r;
  r.lo = (a.lo - b.lo) & M32;
  r.hi = (a.hi - b.hi - (a.lo < b.lo ? 1UL : 0UL)) & M32;
  return r;
}

static int lt64(U64 a, U64 b)
{
  return a.hi < b.hi || (a.hi == b.hi && a.lo < b.lo);
}

static int le64(U64 a, U64 b)
{
  return a.hi < b.hi || (a.hi == b.hi && a.lo <= b.lo);
}

static int iszero64(U64 a)
{
  return a.hi == 0 && a.lo == 0;
}

static U64 shl64(U64 a, int n)
{
  U64 r;
  if (n == 0) return a;
  if (n >= 64) return u64(0, 0);
  if (n >= 32) {
    r.hi = (a.lo << (n - 32)) & M32;
    r.lo = 0;
  } else {
    r.hi = ((a.hi << n) | (a.lo >> (32 - n))) & M32;
    r.lo = (a.lo << n) & M32;
  }
  return r;
}

static U64 shr64(U64 a, int n)
{
  U64 r;
  if (n == 0) return a;
  if (n >= 64) return u64(0, 0);
  if (n >= 32) {
    r.hi = 0;
    r.lo = a.hi >> (n - 32);
  } else {
    r.hi = a.hi >> n;
    r.lo = ((a.lo >> n) | (a.hi << (32 - n))) & M32;
  }
  return r;
}

/* Shift right; if any 1 bits are shifted out, set the lowest bit. */
static U64 shr64jam(U64 a, int n)
{
  U64 r;
  if (n == 0) return a;
  if (n >= 64) return u64(0, iszero64(a) ? 0UL : 1UL);
  r = shr64(a, n);
  if (!iszero64(sub64(a, shl64(r, n)))) r.lo |= 1;
  return r;
}

static unsigned long shr32jam(unsigned long a, int n)
{
  if (n == 0) return a;
  if (n >= 32) return a != 0 ? 1UL : 0UL;
  return (a >> n) | (((a << (32 - n)) & M32) != 0 ? 1UL : 0UL);
}

static int clz32(unsigned long a)
{
  int n = 0;
  a &= M32;
  if (a == 0) return 32;
  while (!(a & 0x80000000UL)) {
    a = (a << 1) & M32;
    n++;
  }
  return n;
}

static int clz64(U64 a)
{
  return a.hi != 0 ? clz32(a.hi) : 32 + clz32(a.lo);
}

/* 32 x 32 -> 64 using 16-bit halves. */
static U64 mul32(unsigned long a, unsigned long b)
{
  unsigned long a0 = a & 0xFFFFUL, a1 = (a >> 16) & 0xFFFFUL;
  unsigned long b0 = b & 0xFFFFUL, b1 = (b >> 16) & 0xFFFFUL;
  unsigned long p00 = a0 * b0, p01 = a0 * b1, p10 = a1 * b0, p11 = a1 * b1;
  unsigned long mid = (p01 + p10) & M32;
  unsigned long midcarry = (mid < p01) ? 0x10000UL : 0UL;
  U64 r;
  r.lo = (p00 + ((mid << 16) & M32)) & M32;
  r.hi = (p11 + (mid >> 16) + midcarry + (r.lo < p00 ? 1UL : 0UL)) & M32;
  return r;
}

/* 64 x 64 -> 128, as (hi, lo) halves. */
static void mul64(U64 a, U64 b, U64 *hi, U64 *lo)
{
  U64 ll = mul32(a.lo, b.lo);
  U64 lh = mul32(a.lo, b.hi);
  U64 hl = mul32(a.hi, b.lo);
  U64 hh = mul32(a.hi, b.hi);
  U64 mid = add64(lh, hl);
  unsigned long midcarry = lt64(mid, lh) ? 1UL : 0UL;  /* carry into bit 96 */
  U64 l, h;

  /* lo = ll + (mid << 32) */
  l.lo = ll.lo;
  l.hi = (ll.hi + mid.lo) & M32;
  /* hi = hh + (mid >> 32) + carries */
  h = add64(hh, u64(midcarry, mid.hi));
  if (l.hi < ll.hi) h = add64(h, u64(0, 1));
  *hi = h;
  *lo = l;
}

/* ---- binary64 --------------------------------------------------------- */

#define D_EXP(a)   ((int)(((a).hi >> 20) & 0x7FF))
#define D_SIGN(a)  ((int)(((a).hi >> 31) & 1))
#define D_FRAC(a)  u64((a).hi & 0xFFFFFUL, (a).lo)

/* Set the implicit integer bit (bit 52). OR, not add: a normalised
   subnormal already has it set. */
static U64 d_with_implicit(U64 sig)
{
  sig.hi |= 0x100000UL;
  return sig;
}

static SfDouble dpack(int sign, int exp, U64 sig)
{
  /* Adds rather than ORs: a carry out of the significand rounds the
     exponent up, as intended. */
  SfDouble r;
  U64 v = add64(u64(((unsigned long)sign << 31) | ((unsigned long)exp << 20), 0),
                sig);
  r.hi = v.hi;
  r.lo = v.lo;
  return r;
}

static SfDouble dmake(unsigned long hi, unsigned long lo)
{
  SfDouble r;
  r.hi = hi & M32;
  r.lo = lo & M32;
  return r;
}

static int d_isnan(SfDouble a)
{
  return D_EXP(a) == 0x7FF && !iszero64(D_FRAC(a));
}

static SfDouble d_default_nan(void)
{
  return dmake(0xFFF80000UL, 0);
}

/* SSE rule: the first NaN operand, quieted. */
static SfDouble d_propagate(SfDouble a, SfDouble b)
{
  SfDouble r = d_isnan(a) ? a : b;
  r.hi |= 0x00080000UL;
  return r;
}

/* sig: the integer bit is at bit 62, the binary point below it, and bits
   0-9 are round bits. exp is biased; it may be out of range. */
static SfDouble d_round_pack(int sign, int exp, U64 sig)
{
  unsigned long round_bits = sig.lo & 0x3FFUL;

  if (exp >= 0x7FD || exp < 0) {
    if (exp > 0x7FD ||
        (exp == 0x7FD && (add64(sig, u64(0, 0x200)).hi & 0x80000000UL))) {
      return dmake(((unsigned long)sign << 31) | 0x7FF00000UL, 0);
    }
    if (exp < 0) {
      sig = shr64jam(sig, -exp);
      exp = 0;
      round_bits = sig.lo & 0x3FFUL;
    }
  }
  sig = shr64(add64(sig, u64(0, 0x200)), 10);
  if (round_bits == 0x200) sig.lo &= ~1UL;    /* tie: to even */
  if (iszero64(sig)) exp = 0;
  return dpack(sign, exp, sig);
}

static SfDouble d_norm_round_pack(int sign, int exp, U64 sig)
{
  int shift = clz64(sig) - 1;
  return d_round_pack(sign, exp - shift, shl64(sig, shift));
}

static void d_norm_subnormal(U64 frac, int *exp, U64 *sig)
{
  int shift = clz64(frac) - 11;
  *sig = shl64(frac, shift);
  *exp = 1 - shift;
}

static SfDouble d_add_sigs(SfDouble a, SfDouble b, int sign)
{
  int aexp = D_EXP(a), bexp = D_EXP(b), zexp, diff = aexp - bexp;
  U64 asig = shl64(D_FRAC(a), 9), bsig = shl64(D_FRAC(b), 9), zsig;

  if (diff > 0) {
    if (aexp == 0x7FF) return iszero64(asig) ? a : d_propagate(a, b);
    if (bexp == 0) diff--;
    else bsig.hi |= 0x20000000UL;
    bsig = shr64jam(bsig, diff);
    zexp = aexp;
  } else if (diff < 0) {
    if (bexp == 0x7FF) {
      return iszero64(bsig) ? dpack(sign, 0x7FF, u64(0, 0)) : d_propagate(a, b);
    }
    if (aexp == 0) diff++;
    else asig.hi |= 0x20000000UL;
    asig = shr64jam(asig, -diff);
    zexp = bexp;
  } else {
    if (aexp == 0x7FF) {
      if (!iszero64(asig) || !iszero64(bsig)) return d_propagate(a, b);
      return a;
    }
    if (aexp == 0) return dpack(sign, 0, shr64(add64(asig, bsig), 9));
    zsig = add64(u64(0x40000000UL, 0), add64(asig, bsig));
    return d_round_pack(sign, aexp, zsig);
  }
  asig.hi |= 0x20000000UL;
  zsig = shl64(add64(asig, bsig), 1);
  zexp--;
  if (zsig.hi & 0x80000000UL) {
    zsig = add64(asig, bsig);
    zexp++;
  }
  return d_round_pack(sign, zexp, zsig);
}

static SfDouble d_sub_sigs(SfDouble a, SfDouble b, int sign)
{
  int aexp = D_EXP(a), bexp = D_EXP(b), zexp, diff = aexp - bexp;
  U64 asig = shl64(D_FRAC(a), 10), bsig = shl64(D_FRAC(b), 10), zsig;

  if (diff > 0) goto a_exp_bigger;
  if (diff < 0) goto b_exp_bigger;
  if (aexp == 0x7FF) {
    if (!iszero64(asig) || !iszero64(bsig)) return d_propagate(a, b);
    return d_default_nan();                       /* inf - inf */
  }
  if (aexp == 0) {
    aexp = 1;
    bexp = 1;
  }
  if (lt64(bsig, asig)) goto a_bigger;
  if (lt64(asig, bsig)) goto b_bigger;
  return dmake(0, 0);                             /* x - x = +0 */

b_exp_bigger:
  if (bexp == 0x7FF) {
    if (!iszero64(bsig)) return d_propagate(a, b);
    return dpack(sign ^ 1, 0x7FF, u64(0, 0));
  }
  if (aexp == 0) diff++;
  else asig.hi |= 0x40000000UL;
  asig = shr64jam(asig, -diff);
  bsig.hi |= 0x40000000UL;
b_bigger:
  zsig = sub64(bsig, asig);
  zexp = bexp;
  sign ^= 1;
  goto norm_round_pack;

a_exp_bigger:
  if (aexp == 0x7FF) return iszero64(asig) ? a : d_propagate(a, b);
  if (bexp == 0) diff--;
  else bsig.hi |= 0x40000000UL;
  bsig = shr64jam(bsig, diff);
  asig.hi |= 0x40000000UL;
a_bigger:
  zsig = sub64(asig, bsig);
  zexp = aexp;
norm_round_pack:
  zexp--;
  return d_norm_round_pack(sign, zexp, zsig);
}

SfDouble sf_dadd(SfDouble a, SfDouble b)
{
  int as = D_SIGN(a);
  return as == D_SIGN(b) ? d_add_sigs(a, b, as) : d_sub_sigs(a, b, as);
}

SfDouble sf_dsub(SfDouble a, SfDouble b)
{
  int as = D_SIGN(a);
  return as == D_SIGN(b) ? d_sub_sigs(a, b, as) : d_add_sigs(a, b, as);
}

SfDouble sf_dneg(SfDouble a)
{
  a.hi ^= 0x80000000UL;
  return a;
}

SfDouble sf_dmul(SfDouble a, SfDouble b)
{
  int aexp = D_EXP(a), bexp = D_EXP(b), zexp;
  int zsign = D_SIGN(a) ^ D_SIGN(b);
  U64 asig = D_FRAC(a), bsig = D_FRAC(b), hi, lo;

  if (aexp == 0x7FF) {
    if (!iszero64(asig) || (bexp == 0x7FF && !iszero64(bsig))) {
      return d_propagate(a, b);
    }
    if (bexp == 0 && iszero64(bsig)) return d_default_nan();   /* inf * 0 */
    return dpack(zsign, 0x7FF, u64(0, 0));
  }
  if (bexp == 0x7FF) {
    if (!iszero64(bsig)) return d_propagate(a, b);
    if (aexp == 0 && iszero64(asig)) return d_default_nan();
    return dpack(zsign, 0x7FF, u64(0, 0));
  }
  if (aexp == 0) {
    if (iszero64(asig)) return dpack(zsign, 0, u64(0, 0));
    d_norm_subnormal(asig, &aexp, &asig);
  }
  if (bexp == 0) {
    if (iszero64(bsig)) return dpack(zsign, 0, u64(0, 0));
    d_norm_subnormal(bsig, &bexp, &bsig);
  }
  zexp = aexp + bexp - 0x3FF;
  asig = shl64(d_with_implicit(asig), 10);
  bsig = shl64(d_with_implicit(bsig), 11);
  mul64(asig, bsig, &hi, &lo);
  if (!iszero64(lo)) hi.lo |= 1;
  if (!(shl64(hi, 1).hi & 0x80000000UL)) {
    hi = shl64(hi, 1);
    zexp--;
  }
  return d_round_pack(zsign, zexp, hi);
}

SfDouble sf_ddiv(SfDouble a, SfDouble b)
{
  int aexp = D_EXP(a), bexp = D_EXP(b), zexp, i;
  int zsign = D_SIGN(a) ^ D_SIGN(b);
  U64 asig = D_FRAC(a), bsig = D_FRAC(b), rem, q;
  unsigned long carry;

  if (aexp == 0x7FF) {
    if (!iszero64(asig)) return d_propagate(a, b);
    if (bexp == 0x7FF) {
      if (!iszero64(bsig)) return d_propagate(a, b);
      return d_default_nan();                     /* inf / inf */
    }
    return dpack(zsign, 0x7FF, u64(0, 0));
  }
  if (bexp == 0x7FF) {
    if (!iszero64(bsig)) return d_propagate(a, b);
    return dpack(zsign, 0, u64(0, 0));
  }
  if (bexp == 0) {
    if (iszero64(bsig)) {
      if (aexp == 0 && iszero64(asig)) return d_default_nan();  /* 0 / 0 */
      return dpack(zsign, 0x7FF, u64(0, 0));                    /* x / 0 */
    }
    d_norm_subnormal(bsig, &bexp, &bsig);
  }
  if (aexp == 0) {
    if (iszero64(asig)) return dpack(zsign, 0, u64(0, 0));
    d_norm_subnormal(asig, &aexp, &asig);
  }
  zexp = aexp - bexp + 0x3FD;
  asig = shl64(d_with_implicit(asig), 10);
  bsig = shl64(d_with_implicit(bsig), 11);
  if (le64(bsig, add64(asig, asig))) {
    asig = shr64(asig, 1);
    zexp++;
  }
  /* q = floor((asig << 64) / bsig), with asig < bsig; sticky = rem != 0.
     The remainder needs 65 bits: carry holds bit 64. */
  rem = asig;
  q = u64(0, 0);
  for (i = 0; i < 64; i++) {
    carry = rem.hi >> 31;
    rem = shl64(rem, 1);
    q = shl64(q, 1);
    if (carry || le64(bsig, rem)) {
      rem = sub64(rem, bsig);
      q.lo |= 1;
    }
  }
  if (!iszero64(rem)) q.lo |= 1;
  return d_round_pack(zsign, zexp, q);
}

int sf_deq(SfDouble a, SfDouble b)
{
  if (d_isnan(a) || d_isnan(b)) return 0;
  if (a.hi == b.hi && a.lo == b.lo) return 1;
  /* +0 == -0 */
  return ((a.hi | b.hi) & 0x7FFFFFFFUL) == 0 && (a.lo | b.lo) == 0;
}

int sf_dne(SfDouble a, SfDouble b)
{
  return !sf_deq(a, b);
}

int sf_dlt(SfDouble a, SfDouble b)
{
  int as = D_SIGN(a), bs = D_SIGN(b);
  U64 av = u64(a.hi, a.lo), bv = u64(b.hi, b.lo);

  if (d_isnan(a) || d_isnan(b)) return 0;
  if (as != bs) {
    return as && (((a.hi | b.hi) & 0x7FFFFFFFUL) != 0 || (a.lo | b.lo) != 0);
  }
  if (av.hi == bv.hi && av.lo == bv.lo) return 0;
  return as ? lt64(bv, av) : lt64(av, bv);
}

int sf_dle(SfDouble a, SfDouble b)
{
  if (d_isnan(a) || d_isnan(b)) return 0;
  return sf_dlt(a, b) || sf_deq(a, b);
}

int sf_dgt(SfDouble a, SfDouble b)
{
  return sf_dlt(b, a);
}

int sf_dge(SfDouble a, SfDouble b)
{
  return sf_dle(b, a);
}

SfDouble sf_i2d(long i)
{
  int sign, shift;
  unsigned long mag;

  if (i == 0) return dmake(0, 0);
  sign = i < 0;
  mag = sign ? ((0UL - (unsigned long)i) & M32) : ((unsigned long)i & M32);
  shift = clz32(mag) + 21;
  return dpack(sign, 0x432 - shift, shl64(u64(0, mag), shift));
}

SfDouble sf_u2d(unsigned long u)
{
  int shift;

  u &= M32;
  if (u == 0) return dmake(0, 0);
  shift = clz32(u) + 21;
  return dpack(0, 0x432 - shift, shl64(u64(0, u), shift));
}

long sf_d2i(SfDouble a)
{
  int aexp = D_EXP(a), sign = D_SIGN(a), shift;
  U64 sig = D_FRAC(a);
  unsigned long mag;

  if (aexp > 0x41E) {
    /* |a| >= 2^32, inf or NaN. Only -2^31 is in range, handled below. */
    return -0x7FFFFFFFL - 1;
  }
  if (aexp < 0x3FF) return 0;                     /* |a| < 1 */
  sig = d_with_implicit(sig);
  shift = 0x433 - aexp;
  mag = shr64(sig, shift).lo;                     /* < 2^32 */
  if (sign) {
    if (mag > 0x80000000UL) return -0x7FFFFFFFL - 1;
    if (mag == 0x80000000UL) return -0x7FFFFFFFL - 1;
    return -(long)mag;
  }
  if (mag > 0x7FFFFFFFUL) return -0x7FFFFFFFL - 1;
  return (long)mag;
}

unsigned long sf_d2u(SfDouble a)
{
  int aexp = D_EXP(a), shift;
  U64 sig = D_FRAC(a);

  /* Matches gcc 12 -m32 SSE2 for (unsigned)double, including ranges C
     leaves undefined. gcc emits: a >= 2^31 ? cvttsd2si(a - 2^31) ^ 2^31
     : cvttsd2si(a). So NaN and a < 2^31 behave like (int)a,
     2^31 <= a < 2^32 truncates, and a >= 2^32 gives 0. */
  if (d_isnan(a) || D_SIGN(a) || aexp < 0x41E) {
    return (unsigned long)sf_d2i(a) & M32;
  }
  if (aexp > 0x41E) return 0;
  sig = d_with_implicit(sig);
  shift = 0x433 - aexp;
  return shr64(sig, shift).lo;
}

/* ---- binary32 --------------------------------------------------------- */

#define F_EXP(a)  ((int)(((a) >> 23) & 0xFF))
#define F_SIGN(a) ((int)(((a) >> 31) & 1))
#define F_FRAC(a) ((a) & 0x7FFFFFUL)

static SfFloat fpack(int sign, int exp, unsigned long sig)
{
  return ((((unsigned long)sign << 31) + ((unsigned long)exp << 23)) + sig) & M32;
}

static int f_isnan(SfFloat a)
{
  return F_EXP(a) == 0xFF && F_FRAC(a) != 0;
}

static SfFloat f_propagate(SfFloat a, SfFloat b)
{
  return ((f_isnan(a) ? a : b) | 0x00400000UL) & M32;
}

#define F_DEFAULT_NAN 0xFFC00000UL

/* sig: integer bit at bit 30, bits 0-6 are round bits. */
static SfFloat f_round_pack(int sign, int exp, unsigned long sig)
{
  unsigned long round_bits = sig & 0x7FUL;

  if (exp >= 0xFD || exp < 0) {
    if (exp > 0xFD || (exp == 0xFD && ((sig + 0x40UL) & 0x80000000UL))) {
      return fpack(sign, 0xFF, 0);
    }
    if (exp < 0) {
      sig = shr32jam(sig, -exp);
      exp = 0;
      round_bits = sig & 0x7FUL;
    }
  }
  sig = ((sig + 0x40UL) & M32) >> 7;
  if (round_bits == 0x40) sig &= ~1UL;
  if (sig == 0) exp = 0;
  return fpack(sign, exp, sig);
}

static SfFloat f_norm_round_pack(int sign, int exp, unsigned long sig)
{
  int shift = clz32(sig) - 1;
  return f_round_pack(sign, exp - shift, (sig << shift) & M32);
}

static void f_norm_subnormal(unsigned long frac, int *exp, unsigned long *sig)
{
  int shift = clz32(frac) - 8;
  *sig = (frac << shift) & M32;
  *exp = 1 - shift;
}

static SfFloat f_add_sigs(SfFloat a, SfFloat b, int sign)
{
  int aexp = F_EXP(a), bexp = F_EXP(b), zexp, diff = aexp - bexp;
  unsigned long asig = F_FRAC(a) << 6, bsig = F_FRAC(b) << 6, zsig;

  if (diff > 0) {
    if (aexp == 0xFF) return asig ? f_propagate(a, b) : a;
    if (bexp == 0) diff--;
    else bsig |= 0x20000000UL;
    bsig = shr32jam(bsig, diff);
    zexp = aexp;
  } else if (diff < 0) {
    if (bexp == 0xFF) return bsig ? f_propagate(a, b) : fpack(sign, 0xFF, 0);
    if (aexp == 0) diff++;
    else asig |= 0x20000000UL;
    asig = shr32jam(asig, -diff);
    zexp = bexp;
  } else {
    if (aexp == 0xFF) return (asig | bsig) ? f_propagate(a, b) : a;
    if (aexp == 0) return fpack(sign, 0, (asig + bsig) >> 6);
    zsig = 0x40000000UL + asig + bsig;
    return f_round_pack(sign, aexp, zsig);
  }
  asig |= 0x20000000UL;
  zsig = ((asig + bsig) << 1) & M32;
  zexp--;
  if (zsig & 0x80000000UL) {
    zsig = asig + bsig;
    zexp++;
  }
  return f_round_pack(sign, zexp, zsig);
}

static SfFloat f_sub_sigs(SfFloat a, SfFloat b, int sign)
{
  int aexp = F_EXP(a), bexp = F_EXP(b), zexp, diff = aexp - bexp;
  unsigned long asig = F_FRAC(a) << 7, bsig = F_FRAC(b) << 7, zsig;

  if (diff > 0) goto a_exp_bigger;
  if (diff < 0) goto b_exp_bigger;
  if (aexp == 0xFF) {
    if (asig | bsig) return f_propagate(a, b);
    return F_DEFAULT_NAN;
  }
  if (aexp == 0) {
    aexp = 1;
    bexp = 1;
  }
  if (bsig < asig) goto a_bigger;
  if (asig < bsig) goto b_bigger;
  return 0;

b_exp_bigger:
  if (bexp == 0xFF) return bsig ? f_propagate(a, b) : fpack(sign ^ 1, 0xFF, 0);
  if (aexp == 0) diff++;
  else asig |= 0x40000000UL;
  asig = shr32jam(asig, -diff);
  bsig |= 0x40000000UL;
b_bigger:
  zsig = bsig - asig;
  zexp = bexp;
  sign ^= 1;
  goto norm_round_pack;

a_exp_bigger:
  if (aexp == 0xFF) return asig ? f_propagate(a, b) : a;
  if (bexp == 0) diff--;
  else bsig |= 0x40000000UL;
  bsig = shr32jam(bsig, diff);
  asig |= 0x40000000UL;
a_bigger:
  zsig = asig - bsig;
  zexp = aexp;
norm_round_pack:
  zexp--;
  return f_norm_round_pack(sign, zexp, zsig);
}

SfFloat sf_fadd(SfFloat a, SfFloat b)
{
  int as = F_SIGN(a);
  a &= M32;
  b &= M32;
  return as == F_SIGN(b) ? f_add_sigs(a, b, as) : f_sub_sigs(a, b, as);
}

SfFloat sf_fsub(SfFloat a, SfFloat b)
{
  int as = F_SIGN(a);
  a &= M32;
  b &= M32;
  return as == F_SIGN(b) ? f_sub_sigs(a, b, as) : f_add_sigs(a, b, as);
}

SfFloat sf_fneg(SfFloat a)
{
  return (a ^ 0x80000000UL) & M32;
}

SfFloat sf_fmul(SfFloat a, SfFloat b)
{
  int aexp = F_EXP(a), bexp = F_EXP(b), zexp;
  int zsign = F_SIGN(a) ^ F_SIGN(b);
  unsigned long asig = F_FRAC(a), bsig = F_FRAC(b), zsig;
  U64 p;

  if (aexp == 0xFF) {
    if (asig || (bexp == 0xFF && bsig)) return f_propagate(a, b);
    if (bexp == 0 && bsig == 0) return F_DEFAULT_NAN;
    return fpack(zsign, 0xFF, 0);
  }
  if (bexp == 0xFF) {
    if (bsig) return f_propagate(a, b);
    if (aexp == 0 && asig == 0) return F_DEFAULT_NAN;
    return fpack(zsign, 0xFF, 0);
  }
  if (aexp == 0) {
    if (asig == 0) return fpack(zsign, 0, 0);
    f_norm_subnormal(asig, &aexp, &asig);
  }
  if (bexp == 0) {
    if (bsig == 0) return fpack(zsign, 0, 0);
    f_norm_subnormal(bsig, &bexp, &bsig);
  }
  zexp = aexp + bexp - 0x7F;
  asig = ((asig | 0x00800000UL) << 7) & M32;
  bsig = ((bsig | 0x00800000UL) << 8) & M32;
  p = mul32(asig, bsig);
  zsig = p.hi | (p.lo != 0 ? 1UL : 0UL);
  if (!((zsig << 1) & 0x80000000UL)) {
    zsig = (zsig << 1) & M32;
    zexp--;
  }
  return f_round_pack(zsign, zexp, zsig);
}

SfFloat sf_fdiv(SfFloat a, SfFloat b)
{
  int aexp = F_EXP(a), bexp = F_EXP(b), zexp, i;
  int zsign = F_SIGN(a) ^ F_SIGN(b);
  unsigned long asig = F_FRAC(a), bsig = F_FRAC(b), rem, q, carry;

  if (aexp == 0xFF) {
    if (asig) return f_propagate(a, b);
    if (bexp == 0xFF) return bsig ? f_propagate(a, b) : F_DEFAULT_NAN;
    return fpack(zsign, 0xFF, 0);
  }
  if (bexp == 0xFF) return bsig ? f_propagate(a, b) : fpack(zsign, 0, 0);
  if (bexp == 0) {
    if (bsig == 0) {
      if (aexp == 0 && asig == 0) return F_DEFAULT_NAN;
      return fpack(zsign, 0xFF, 0);
    }
    f_norm_subnormal(bsig, &bexp, &bsig);
  }
  if (aexp == 0) {
    if (asig == 0) return fpack(zsign, 0, 0);
    f_norm_subnormal(asig, &aexp, &asig);
  }
  zexp = aexp - bexp + 0x7D;
  asig = ((asig | 0x00800000UL) << 7) & M32;
  bsig = ((bsig | 0x00800000UL) << 8) & M32;
  if (bsig <= ((asig + asig) & M32) && !((asig + asig) < asig)) {
    asig >>= 1;
    zexp++;
  }
  /* q = floor((asig << 32) / bsig), asig < bsig; 33-bit remainder. */
  rem = asig;
  q = 0;
  for (i = 0; i < 32; i++) {
    carry = rem >> 31;
    rem = (rem << 1) & M32;
    q = (q << 1) & M32;
    if (carry || bsig <= rem) {
      rem = (rem - bsig) & M32;
      q |= 1;
    }
  }
  if (rem != 0) q |= 1;
  return f_round_pack(zsign, zexp, q);
}

int sf_feq(SfFloat a, SfFloat b)
{
  a &= M32;
  b &= M32;
  if (f_isnan(a) || f_isnan(b)) return 0;
  return a == b || ((a | b) & 0x7FFFFFFFUL) == 0;
}

int sf_fne(SfFloat a, SfFloat b)
{
  return !sf_feq(a, b);
}

int sf_flt(SfFloat a, SfFloat b)
{
  int as, bs;
  a &= M32;
  b &= M32;
  as = F_SIGN(a);
  bs = F_SIGN(b);
  if (f_isnan(a) || f_isnan(b)) return 0;
  if (as != bs) return as && ((a | b) & 0x7FFFFFFFUL) != 0;
  if (a == b) return 0;
  return as ? b < a : a < b;
}

int sf_fle(SfFloat a, SfFloat b)
{
  if (f_isnan(a & M32) || f_isnan(b & M32)) return 0;
  return sf_flt(a, b) || sf_feq(a, b);
}

int sf_fgt(SfFloat a, SfFloat b)
{
  return sf_flt(b, a);
}

int sf_fge(SfFloat a, SfFloat b)
{
  return sf_fle(b, a);
}

SfFloat sf_i2f(long i)
{
  int sign;
  unsigned long mag;

  if (i == 0) return 0;
  sign = i < 0;
  mag = sign ? ((0UL - (unsigned long)i) & M32) : ((unsigned long)i & M32);
  if (mag & 0x80000000UL) return fpack(1, 0x9E, 0);   /* -2^31 */
  return f_norm_round_pack(sign, 0x9C, mag);
}

SfFloat sf_u2f(unsigned long u)
{
  u &= M32;
  if (u == 0) return 0;
  if (u & 0x80000000UL) {
    /* Keep a sticky bit while making room for the integer bit at 30. */
    return f_round_pack(0, 0x9D, (u >> 1) | (u & 1));
  }
  return f_norm_round_pack(0, 0x9C, u);
}

long sf_f2i(SfFloat a)
{
  int aexp = F_EXP(a & M32), sign = F_SIGN(a & M32), shift;
  unsigned long sig = F_FRAC(a), mag;

  if (aexp > 0x9D) return -0x7FFFFFFFL - 1;     /* |a| >= 2^31, inf, NaN */
  if (aexp < 0x7F) return 0;
  sig = (sig | 0x00800000UL) << 8;              /* integer bit at 31 */
  shift = 0x9E - aexp;
  mag = (sig & M32) >> shift;
  return sign ? -(long)mag : (long)mag;
}

unsigned long sf_f2u(SfFloat a)
{
  int aexp = F_EXP(a & M32), shift;
  unsigned long sig = F_FRAC(a);

  /* As sf_d2u: gcc 12 -m32 SSE2 semantics for (unsigned)float. */
  if (f_isnan(a & M32) || F_SIGN(a & M32) || aexp < 0x9E) {
    return (unsigned long)sf_f2i(a) & M32;
  }
  if (aexp > 0x9E) return 0;
  sig = ((sig | 0x00800000UL) << 8) & M32;
  shift = 0x9E - aexp;
  return sig >> shift;
}

SfDouble sf_f2d(SfFloat a)
{
  int aexp = F_EXP(a & M32), sign = F_SIGN(a & M32);
  unsigned long sig = F_FRAC(a);

  if (aexp == 0xFF) {
    if (sig) {
      /* Quiet NaN, payload moved to the top of the fraction. */
      U64 f = shl64(u64(0, sig), 29);
      return dmake(((unsigned long)sign << 31) | 0x7FF80000UL | f.hi, f.lo);
    }
    return dpack(sign, 0x7FF, u64(0, 0));
  }
  if (aexp == 0) {
    if (sig == 0) return dpack(sign, 0, u64(0, 0));
    f_norm_subnormal(sig, &aexp, &sig);
    aexp--;
  }
  return dpack(sign, aexp + 0x380, shl64(u64(0, sig), 29));
}

SfFloat sf_d2f(SfDouble a)
{
  int aexp = D_EXP(a), sign = D_SIGN(a);
  U64 frac = D_FRAC(a);
  unsigned long zsig;

  if (aexp == 0x7FF) {
    if (!iszero64(frac)) {
      unsigned long payload = shr64(frac, 29).lo;
      return (((unsigned long)sign << 31) | 0x7FC00000UL | payload) & M32;
    }
    return fpack(sign, 0xFF, 0);
  }
  zsig = shr64jam(frac, 22).lo;
  if (aexp || zsig) {
    zsig |= 0x40000000UL;
    aexp -= 0x381;
  }
  return f_round_pack(sign, aexp, zsig);
}
