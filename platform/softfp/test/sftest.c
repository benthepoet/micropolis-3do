/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * PC test for platform/softfp: every operation against the host's x86
 * SSE2 scalar arithmetic, bit for bit. Build with the reference flags
 * (-m32 -msse2 -mfpmath=sse -ffp-contract=off -O0) so the native side is
 * plain addsd/mulss/cvttsd2si and friends. See the Makefile.
 *
 * Usage: sftest [iterations-per-generator]   (default 1000000)
 * Exit status 0 only if there are no mismatches.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../softfp.h"

/* ---- deterministic PRNG (xorshift32; never C rand()) ------------------ */

static unsigned long rng_state = 2463534242UL;

static unsigned long rnd32(void)
{
  unsigned long x = rng_state;
  x ^= (x << 13) & 0xFFFFFFFFUL;
  x ^= x >> 17;
  x ^= (x << 5) & 0xFFFFFFFFUL;
  rng_state = x & 0xFFFFFFFFUL;
  return rng_state;
}

/* ---- host <-> soft conversions ---------------------------------------- */

static int little_endian;

static SfDouble from_host_d(double d)
{
  unsigned long w[2];
  SfDouble r;
  memcpy(w, &d, 8);
  r.hi = little_endian ? w[1] : w[0];
  r.lo = little_endian ? w[0] : w[1];
  return r;
}

static double to_host_d(SfDouble s)
{
  unsigned long w[2];
  double d;
  w[0] = little_endian ? s.lo : s.hi;
  w[1] = little_endian ? s.hi : s.lo;
  memcpy(&d, w, 8);
  return d;
}

static SfFloat from_host_f(float f)
{
  unsigned long u;
  memcpy(&u, &f, 4);
  return u;
}

static float to_host_f(SfFloat u)
{
  float f;
  memcpy(&f, &u, 4);
  return f;
}

static int d_isnan_bits(SfDouble a)
{
  return ((a.hi >> 20) & 0x7FF) == 0x7FF && ((a.hi & 0xFFFFFUL) | a.lo) != 0;
}

static int f_isnan_bits(SfFloat a)
{
  return ((a >> 23) & 0xFF) == 0xFF && (a & 0x7FFFFFUL) != 0;
}

/* ---- input generators ------------------------------------------------- */

static SfDouble special_d[] = {
  {0x00000000UL, 0x00000000UL}, {0x80000000UL, 0x00000000UL},  /* +-0 */
  {0x7FF00000UL, 0x00000000UL}, {0xFFF00000UL, 0x00000000UL},  /* +-inf */
  {0x7FF80000UL, 0x00000000UL}, {0x7FF00000UL, 0x00000001UL},  /* qNaN, sNaN */
  {0x00000000UL, 0x00000001UL}, {0x000FFFFFUL, 0xFFFFFFFFUL},  /* subnormals */
  {0x00100000UL, 0x00000000UL}, {0x7FEFFFFFUL, 0xFFFFFFFFUL},  /* min/max normal */
  {0x3FF00000UL, 0x00000000UL}, {0xBFF00000UL, 0x00000000UL},  /* +-1 */
  {0x3FE00000UL, 0x00000000UL}, {0x41E00000UL, 0x00000000UL},  /* 0.5, 2^31 */
  {0xC1E00000UL, 0x00000000UL}, {0x41DFFFFFUL, 0xFFE00000UL},  /* -2^31, 2^31-1 */
  {0x41EFFFFFUL, 0xFFE00000UL}, {0x41F00000UL, 0x00000000UL},  /* 2^32-1, 2^32 */
  {0x3FE66666UL, 0x66666666UL}, {0xC1E00000UL, 0x00100000UL}   /* .7, -2^31-.5 */
};
#define N_SPECIAL_D ((int)(sizeof(special_d) / sizeof(special_d[0])))

static SfDouble gen_d(int kind)
{
  SfDouble r;
  unsigned long e, sign;

  switch (kind) {
  case 0:                                     /* any bit pattern */
    r.hi = rnd32();
    r.lo = rnd32();
    return r;
  case 1:                                     /* exponents near 1.0 */
    sign = (rnd32() & 1) << 31;
    e = 1023 - 40 + rnd32() % 81;
    r.hi = sign | (e << 20) | (rnd32() & 0xFFFFFUL);
    r.lo = rnd32();
    return r;
  case 2:                                     /* short significands: ties */
    sign = (rnd32() & 1) << 31;
    e = 1023 - 20 + rnd32() % 41;
    r.hi = sign | (e << 20) | (rnd32() & 0xFFFFFUL);
    r.lo = rnd32() & (0xFFFFFFFFUL << (rnd32() % 32));
    if (rnd32() & 1) r.lo = 0;
    return r;
  case 3:                                     /* subnormal and tiny */
    sign = (rnd32() & 1) << 31;
    e = rnd32() % 60;
    r.hi = sign | (e << 20) | (rnd32() & 0xFFFFFUL);
    r.lo = rnd32();
    return r;
  case 4:                                     /* huge */
    sign = (rnd32() & 1) << 31;
    e = 2046 - rnd32() % 60;
    r.hi = sign | (e << 20) | (rnd32() & 0xFFFFFUL);
    r.lo = rnd32();
    return r;
  case 5:                                     /* integers, as the sim uses */
    return from_host_d((double)(long)(rnd32() % 2000001UL) - 1000000.0);
  default:
    return special_d[rnd32() % N_SPECIAL_D];
  }
}
#define N_KINDS 7

static SfFloat gen_f(int kind)
{
  unsigned long sign = (rnd32() & 1) << 31, e;

  switch (kind) {
  case 0:
    return rnd32();
  case 1:
    e = 127 - 20 + rnd32() % 41;
    return sign | (e << 23) | (rnd32() & 0x7FFFFFUL);
  case 2:
    e = 127 - 10 + rnd32() % 21;
    return sign | (e << 23) |
           (rnd32() & 0x7FFFFFUL & (0xFFFFFFFFUL << (rnd32() % 23)));
  case 3:
    e = rnd32() % 30;
    return sign | (e << 23) | (rnd32() & 0x7FFFFFUL);
  case 4:
    e = 254 - rnd32() % 30;
    return sign | (e << 23) | (rnd32() & 0x7FFFFFUL);
  case 5:
    return from_host_f((float)((long)(rnd32() % 200001UL) - 100000L));
  default: {
    static const unsigned long sp[] = {
      0, 0x80000000UL, 0x7F800000UL, 0xFF800000UL, 0x7FC00000UL,
      0x7F800001UL, 1, 0x007FFFFFUL, 0x00800000UL, 0x7F7FFFFFUL,
      0x3F800000UL, 0xBF800000UL, 0x4F000000UL, 0xCF000000UL, 0x3F333333UL
    };
    return sp[rnd32() % (sizeof(sp) / sizeof(sp[0]))];
  }
  }
}

/* ---- checking --------------------------------------------------------- */

static unsigned long n_checks, n_fail;

static void fail_d(const char *op, SfDouble a, SfDouble b, SfDouble want,
                   SfDouble got)
{
  if (n_fail++ < 20) {
    printf("FAIL %s a=%08lx%08lx b=%08lx%08lx want=%08lx%08lx got=%08lx%08lx\n",
           op, a.hi, a.lo, b.hi, b.lo, want.hi, want.lo, got.hi, got.lo);
  }
}

/* NaN payloads are only compared when no input is a NaN: then the result
   must be exactly SSE's default NaN. With NaN inputs, which operand an
   instruction treats as "first" is the compiler's choice. */
static int nan_inputs;

static void check_d(const char *op, SfDouble a, SfDouble b, SfDouble want,
                    SfDouble got)
{
  n_checks++;
  if (nan_inputs && d_isnan_bits(want) && d_isnan_bits(got)) return;
  if (want.hi != got.hi || want.lo != got.lo) fail_d(op, a, b, want, got);
}

static void check_f(const char *op, SfFloat a, SfFloat b, SfFloat want,
                    SfFloat got)
{
  n_checks++;
  if (nan_inputs && f_isnan_bits(want) && f_isnan_bits(got)) return;
  if (want != got && n_fail++ < 20) {
    printf("FAIL %s a=%08lx b=%08lx want=%08lx got=%08lx\n", op, a, b, want,
           got);
  }
}

static void check_i(const char *op, unsigned long a_hi, unsigned long a_lo,
                    unsigned long b, long want, long got)
{
  n_checks++;
  if (want != got && n_fail++ < 20) {
    printf("FAIL %s a=%08lx%08lx b=%08lx want=%ld got=%ld\n", op, a_hi, a_lo,
           b, want, got);
  }
}

/* volatile keeps gcc from folding or reordering the native operations. */
static volatile double vd1, vd2;
static volatile float vf1, vf2;

static void test_double(SfDouble a, SfDouble b)
{
  volatile double r;
  double ha = to_host_d(a), hb = to_host_d(b);

  nan_inputs = d_isnan_bits(a) || d_isnan_bits(b);
  vd1 = ha;
  vd2 = hb;
  r = vd1 + vd2; check_d("dadd", a, b, from_host_d(r), sf_dadd(a, b));
  r = vd1 - vd2; check_d("dsub", a, b, from_host_d(r), sf_dsub(a, b));
  r = vd1 * vd2; check_d("dmul", a, b, from_host_d(r), sf_dmul(a, b));
  r = vd1 / vd2; check_d("ddiv", a, b, from_host_d(r), sf_ddiv(a, b));
  r = -vd1;      check_d("dneg", a, b, from_host_d(r), sf_dneg(a));
  check_i("deq", a.hi, a.lo, b.hi, vd1 == vd2, sf_deq(a, b));
  check_i("dne", a.hi, a.lo, b.hi, vd1 != vd2, sf_dne(a, b));
  check_i("dlt", a.hi, a.lo, b.hi, vd1 < vd2, sf_dlt(a, b));
  check_i("dle", a.hi, a.lo, b.hi, vd1 <= vd2, sf_dle(a, b));
  check_i("dgt", a.hi, a.lo, b.hi, vd1 > vd2, sf_dgt(a, b));
  check_i("dge", a.hi, a.lo, b.hi, vd1 >= vd2, sf_dge(a, b));
  {
    volatile int iv = (int)vd1;       /* cvttsd2si: 0x80000000 if invalid */
    volatile float fv = (float)vd1;
    check_i("d2i", a.hi, a.lo, 0, (long)iv, sf_d2i(a));
    check_f("d2f", a.hi, a.lo, from_host_f(fv), sf_d2f(a));
  }
  /* d2u over every input: sf_d2u matches gcc 12 even where C leaves the
     result undefined. */
  {
    volatile unsigned int uv = (unsigned int)vd1;
    check_i("d2u", a.hi, a.lo, 0, (long)uv, (long)sf_d2u(a));
  }
}

static void test_float(SfFloat a, SfFloat b)
{
  volatile float r;
  float ha = to_host_f(a);

  nan_inputs = f_isnan_bits(a) || f_isnan_bits(b);
  vf1 = ha;
  vf2 = to_host_f(b);
  r = vf1 + vf2; check_f("fadd", a, b, from_host_f(r), sf_fadd(a, b));
  r = vf1 - vf2; check_f("fsub", a, b, from_host_f(r), sf_fsub(a, b));
  r = vf1 * vf2; check_f("fmul", a, b, from_host_f(r), sf_fmul(a, b));
  r = vf1 / vf2; check_f("fdiv", a, b, from_host_f(r), sf_fdiv(a, b));
  r = -vf1;      check_f("fneg", a, b, from_host_f(r), sf_fneg(a));
  check_i("feq", 0, a, b, vf1 == vf2, sf_feq(a, b));
  check_i("fne", 0, a, b, vf1 != vf2, sf_fne(a, b));
  check_i("flt", 0, a, b, vf1 < vf2, sf_flt(a, b));
  check_i("fle", 0, a, b, vf1 <= vf2, sf_fle(a, b));
  check_i("fgt", 0, a, b, vf1 > vf2, sf_fgt(a, b));
  check_i("fge", 0, a, b, vf1 >= vf2, sf_fge(a, b));
  {
    volatile int iv = (int)vf1;
    volatile double dv = (double)vf1;
    check_i("f2i", 0, a, 0, (long)iv, sf_f2i(a));
    check_d("f2d", from_host_d(0.0), from_host_d(0.0), from_host_d(dv),
            sf_f2d(a));
  }
  {
    volatile unsigned int uv = (unsigned int)vf1;
    check_i("f2u", 0, a, 0, (long)uv, (long)sf_f2u(a));
  }
}

static void test_int(unsigned long u)
{
  /* u reinterpreted as a two's complement 32-bit value, portably. */
  volatile long si = (u & 0x80000000UL) ? -(long)(~u & 0x7FFFFFFFUL) - 1
                                        : (long)u;
  volatile unsigned int ui = (unsigned int)u;
  volatile double d;
  volatile float f;

  nan_inputs = 0;
  d = (double)si; check_d("i2d", from_host_d(0.0), from_host_d(0.0), from_host_d(d), sf_i2d(si));
  d = (double)ui; check_d("u2d", from_host_d(0.0), from_host_d(0.0), from_host_d(d), sf_u2d(ui));
  nan_inputs = 0;
  f = (float)si;  check_f("i2f", (SfFloat)si, 0, from_host_f(f), sf_i2f(si));
  f = (float)ui;  check_f("u2f", ui, 0, from_host_f(f), sf_u2f(ui));
}

int main(int argc, char **argv)
{
  long iters = argc > 1 ? atol(argv[1]) : 1000000L;
  long i;
  int ka, kb;
  unsigned long one = 1;

  little_endian = *(unsigned char *)&one == 1;
  if (sizeof(double) != 8 || sizeof(float) != 4) {
    printf("unexpected float sizes\n");
    return 2;
  }

  /* Every special against every special. */
  for (ka = 0; ka < N_SPECIAL_D; ka++)
    for (kb = 0; kb < N_SPECIAL_D; kb++)
      test_double(special_d[ka], special_d[kb]);

  /* Every generator pairing. */
  for (ka = 0; ka < N_KINDS; ka++) {
    for (kb = 0; kb < N_KINDS; kb++) {
      for (i = 0; i < iters / N_KINDS; i++) {
        SfDouble a = gen_d(ka), b = gen_d(kb);
        test_double(a, b);
        /* near-cancellation: b differs from a in the last few bits */
        if ((i & 7) == 0) {
          SfDouble c = a;
          c.lo ^= rnd32() & 0xFF;
          test_double(a, c);
        }
        test_float(gen_f(ka), gen_f(kb));
      }
    }
  }
  for (i = 0; i < iters; i++) test_int(rnd32());
  test_int(0); test_int(0x80000000UL); test_int(0x7FFFFFFFUL);
  test_int(0xFFFFFFFFUL); test_int(0x01000001UL); test_int(0x00FFFFFFUL);

  printf("softfp: %lu checks, %lu mismatches\n", n_checks, n_fail);
  return n_fail == 0 ? 0 : 1;
}
