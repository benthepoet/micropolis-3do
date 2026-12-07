/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Expression kernel shared by the PC and ARM soft-float tests. gcc (SSE2)
 * computes the expected results; Norcroft compiles the same source into
 * calls to platform/softfp/norcroft_abi.c. The expressions include shapes
 * that make Norcroft use its reversed helpers (_drsb, _drdiv and so on),
 * and the shapes the simulation uses (int * 0.7, float percentages).
 */
#include "kernel.h"

static int big_endian(void)
{
  unsigned long one = 1;
  return *(unsigned char *)&one == 0;
}

static double mkd(unsigned long hi, unsigned long lo)
{
  union { double d; unsigned long w[2]; } u;
  int be = big_endian();
  u.w[be ? 0 : 1] = hi;
  u.w[be ? 1 : 0] = lo;
  return u.d;
}

static float mkf(unsigned long w)
{
  union { float f; unsigned long w; } u;
  u.w = w;
  return u.f;
}

static unsigned long *putd(unsigned long *o, double d)
{
  union { double d; unsigned long w[2]; } u;
  int be = big_endian();
  u.d = d;
  *o++ = u.w[be ? 0 : 1];
  *o++ = u.w[be ? 1 : 0];
  return o;
}

static unsigned long *putf(unsigned long *o, float f)
{
  union { float f; unsigned long w; } u;
  u.f = f;
  *o++ = u.w;
  return o;
}

static unsigned long *puti(unsigned long *o, long i)
{
  *o++ = (unsigned long)i & 0xFFFFFFFFUL;
  return o;
}

/* Types of the output words, in order: D = double (2 words), F = float,
   I = int. Must match kernel() below. */
const char kernel_types[] =
  "DDDDDDDDDDDDDDDD" "IIIIIIIII"
  "FFFFFFFFFFFFF" "D" "IIIIIII" "DFD" "DD" "FFFF";

void kernel(const unsigned long *in, unsigned long *out)
{
  double a = mkd(in[0], in[1]), b = mkd(in[2], in[3]);
  float fa = mkf(in[4]), fb = mkf(in[5]);
  int i = (in[6] & 0x80000000UL) ? -(int)(~in[6] & 0x7FFFFFFFUL) - 1
                                 : (int)in[6];
  unsigned long *o = out;

  /* double arithmetic */
  o = putd(o, a + b);
  o = putd(o, a - b);
  o = putd(o, b - a);
  o = putd(o, a * b);
  o = putd(o, a / b);
  o = putd(o, b / a);
  o = putd(o, (a + b) / a);
  o = putd(o, a / (a + b));
  o = putd(o, (a * b) - a);
  o = putd(o, a - (a * b));
  o = putd(o, 2.0 / a);
  o = putd(o, a / 3.0);
  o = putd(o, 1.0 - a);
  o = putd(o, -a);
  o = putd(o, a * .7);
  o = putd(o, (a - b) * (b - a));
  /* double -> int and comparisons */
  o = puti(o, (int)a);
  o = puti(o, a < b);
  o = puti(o, a > b);
  o = puti(o, a <= b);
  o = puti(o, a >= b);
  o = puti(o, a == b);
  o = puti(o, a != b);
  o = puti(o, (int)(i * .7));             /* s_eval.c: LVAverage * .7 */
  o = puti(o, (int)(b - a));
  /* float arithmetic */
  o = putf(o, fa + fb);
  o = putf(o, fa - fb);
  o = putf(o, fb - fa);
  o = putf(o, fa * fb);
  o = putf(o, fa / fb);
  o = putf(o, fb / fa);
  o = putf(o, (fa + fb) / fa);
  o = putf(o, fa / (fa + fb));
  o = putf(o, 3.0f - fa);
  o = putf(o, fa / 3.0f);
  o = putf(o, -fa);
  o = putf(o, (float)a);
  o = putf(o, (float)i);
  o = putd(o, (double)fa);
  /* float -> int and comparisons */
  o = puti(o, (int)fa);
  o = puti(o, fa < fb);
  o = puti(o, fa > fb);
  o = puti(o, fa <= fb);
  o = puti(o, fa >= fb);
  o = puti(o, fa == fb);
  o = puti(o, fa != fb);
  /* mixed precision and int conversions */
  o = putd(o, fa / 3.0);
  o = putf(o, (float)(i * fa));
  o = putd(o, a + fa);
  o = putd(o, (double)i);
  o = putd(o, i / a);
  /* w_tool.c ToolDrag shapes: ABS(tx - lx) with int lx, step = .3 / adx */
  {
    float t = fa - i;
    o = putf(o, (t < 0) ? -(fa - i) : (fa - i));
    o = putf(o, i - fa);
    o = putf(o, (float)(.3 / (i == 0 ? 1 : i)));
    o = putf(o, (fb - i) * (float)(.3 / (i == 0 ? 1 : i)));
  }
}
