/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Norcroft ARM C soft-float entry points (-fpu none, apcs softfp),
 * implemented on top of softfp.c. 3DO builds only.
 *
 * Norcroft compiles each float/double operation into a call to one of
 * these. The calling convention, seen in the compiler's output:
 *   - a double argument occupies two registers, high word first
 *     (big-endian): the first argument in r0/r1, the second in r2/r3;
 *   - a float argument is its 32-bit pattern in one register;
 *   - results come back in r0 (r0/r1 for a double).
 * That is APCS softfp for prototyped double and float parameters, so
 * plain C functions with these prototypes have the right interface. The
 * bodies move the bits through unions only: assigning a double is a
 * register/memory copy, so no soft-float call is made from inside here.
 *
 * Reversed forms: Norcroft calls _drsb(x, y) for y - x and _drdiv(x, y)
 * for y / x (likewise _frsb and _frdiv). platform/softfp/test/armtest
 * checks that against gcc's results for the same expressions.
 */

#include "softfp.h"

typedef union {
  double d;
  unsigned long w[2];   /* big-endian: w[0] is the high word */
} DBits;

typedef union {
  float f;
  unsigned long w;
} FBits;

static SfDouble sd(double d)
{
  DBits u;
  SfDouble s;
  u.d = d;
  s.hi = u.w[0];
  s.lo = u.w[1];
  return s;
}

static double hd(SfDouble s)
{
  DBits u;
  u.w[0] = s.hi;
  u.w[1] = s.lo;
  return u.d;
}

static SfFloat sf(float f)
{
  FBits u;
  u.f = f;
  return u.w;
}

static float hf(SfFloat s)
{
  FBits u;
  u.w = s;
  return u.f;
}

double _dadd(double a, double b) { return hd(sf_dadd(sd(a), sd(b))); }
double _dsub(double a, double b) { return hd(sf_dsub(sd(a), sd(b))); }
double _drsb(double a, double b) { return hd(sf_dsub(sd(b), sd(a))); }
double _dmul(double a, double b) { return hd(sf_dmul(sd(a), sd(b))); }
double _ddiv(double a, double b) { return hd(sf_ddiv(sd(a), sd(b))); }
double _drdiv(double a, double b) { return hd(sf_ddiv(sd(b), sd(a))); }
double _dneg(double a) { return hd(sf_dneg(sd(a))); }
double _dflt(int i) { return hd(sf_i2d((long)i)); }
double _dfltu(unsigned int u) { return hd(sf_u2d((unsigned long)u)); }
int _dfix(double a) { return (int)sf_d2i(sd(a)); }
unsigned int _dfixu(double a) { return (unsigned int)sf_d2u(sd(a)); }
int _deq(double a, double b) { return sf_deq(sd(a), sd(b)); }
int _dneq(double a, double b) { return sf_dne(sd(a), sd(b)); }
int _dgr(double a, double b) { return sf_dgt(sd(a), sd(b)); }
int _dgeq(double a, double b) { return sf_dge(sd(a), sd(b)); }
int _dls(double a, double b) { return sf_dlt(sd(a), sd(b)); }
int _dleq(double a, double b) { return sf_dle(sd(a), sd(b)); }
float _d2f(double a) { return hf(sf_d2f(sd(a))); }
double _f2d(float a) { return hd(sf_f2d(sf(a))); }

float _fadd(float a, float b) { return hf(sf_fadd(sf(a), sf(b))); }
float _fsub(float a, float b) { return hf(sf_fsub(sf(a), sf(b))); }
float _frsb(float a, float b) { return hf(sf_fsub(sf(b), sf(a))); }
float _fmul(float a, float b) { return hf(sf_fmul(sf(a), sf(b))); }
float _fdiv(float a, float b) { return hf(sf_fdiv(sf(a), sf(b))); }
float _frdiv(float a, float b) { return hf(sf_fdiv(sf(b), sf(a))); }
float _fneg(float a) { return hf(sf_fneg(sf(a))); }
float _fflt(int i) { return hf(sf_i2f((long)i)); }
float _ffltu(unsigned int u) { return hf(sf_u2f((unsigned long)u)); }
int _ffix(float a) { return (int)sf_f2i(sf(a)); }
unsigned int _ffixu(float a) { return (unsigned int)sf_f2u(sf(a)); }
int _feq(float a, float b) { return sf_feq(sf(a), sf(b)); }
int _fneq(float a, float b) { return sf_fne(sf(a), sf(b)); }
int _fgr(float a, float b) { return sf_fgt(sf(a), sf(b)); }
int _fgeq(float a, float b) { return sf_fge(sf(a), sf(b)); }
int _fls(float a, float b) { return sf_flt(sf(a), sf(b)); }
int _fleq(float a, float b) { return sf_fle(sf(a), sf(b)); }
