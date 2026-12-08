/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * IEEE-754 soft-float for the Micropolis 3DO port.
 *
 * The 3DO's ARM60 has no FPU, and the 3do-devkit has no soft-float
 * library for Norcroft's -fpu none code (docs/M0A_NORCROFT.md). This
 * library supplies one. It is strict C89, using only 32-bit unsigned
 * arithmetic, so the same source builds and is tested on the PC.
 *
 * The goal is bit-for-bit agreement with the PC reference, which uses
 * x86 SSE2 scalar arithmetic in its default mode (round to nearest even,
 * no flush-to-zero, no denormals-are-zero). For every finite or infinite
 * result that means correctly rounded IEEE-754 results, with gradual
 * underflow. NaN results follow SSE: an invalid operation gives the
 * default NaN (sign set, quiet bit set). Otherwise the first NaN operand
 * is returned, quieted. Which operand a compiler treats as "first" can
 * differ, so NaN payloads are not part of the accuracy guarantee.
 *
 * Exceptions and flags are not modelled. Rounding is always nearest-even.
 */
#ifndef SOFTFP_H
#define SOFTFP_H

/* binary64 as two 32-bit words: hi = sign, exponent, top 20 fraction
   bits; lo = low 32 fraction bits. */
typedef struct SfDouble {
  unsigned long hi;
  unsigned long lo;
} SfDouble;

/* binary32 bit pattern in the low 32 bits. */
typedef unsigned long SfFloat;

/* Double precision arithmetic: a op b. */
SfDouble sf_dadd(SfDouble a, SfDouble b);
SfDouble sf_dsub(SfDouble a, SfDouble b);
SfDouble sf_dmul(SfDouble a, SfDouble b);
SfDouble sf_ddiv(SfDouble a, SfDouble b);
SfDouble sf_dneg(SfDouble a);

/* Double precision comparisons: 1 if true, 0 if false. Any NaN operand
   makes every comparison false except sf_dne. */
int sf_deq(SfDouble a, SfDouble b);
int sf_dne(SfDouble a, SfDouble b);
int sf_dlt(SfDouble a, SfDouble b);
int sf_dle(SfDouble a, SfDouble b);
int sf_dgt(SfDouble a, SfDouble b);
int sf_dge(SfDouble a, SfDouble b);

/* Single precision arithmetic and comparisons. */
SfFloat sf_fadd(SfFloat a, SfFloat b);
SfFloat sf_fsub(SfFloat a, SfFloat b);
SfFloat sf_fmul(SfFloat a, SfFloat b);
SfFloat sf_fdiv(SfFloat a, SfFloat b);
SfFloat sf_fneg(SfFloat a);
int sf_feq(SfFloat a, SfFloat b);
int sf_fne(SfFloat a, SfFloat b);
int sf_flt(SfFloat a, SfFloat b);
int sf_fle(SfFloat a, SfFloat b);
int sf_fgt(SfFloat a, SfFloat b);
int sf_fge(SfFloat a, SfFloat b);

/* Conversions. Integer results truncate toward zero. For signed
   results, a value out of range, or NaN, gives 0x80000000 (SSE's
   "integer indefinite"). Unsigned results follow gcc 12 -m32 SSE2
   exactly, including the ranges C leaves undefined: NaN and values below
   2^31 convert as (unsigned)(int)a, and values from 2^32 up give 0. */
SfDouble sf_i2d(long i);
SfDouble sf_u2d(unsigned long u);
long sf_d2i(SfDouble a);
unsigned long sf_d2u(SfDouble a);
SfFloat sf_i2f(long i);
SfFloat sf_u2f(unsigned long u);
long sf_f2i(SfFloat a);
unsigned long sf_f2u(SfFloat a);
SfDouble sf_f2d(SfFloat a);
SfFloat sf_d2f(SfDouble a);

#endif
