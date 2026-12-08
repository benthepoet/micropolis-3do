/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * ARM side of the soft-float test, run in the ARMulator: compute the
 * expression kernel with Norcroft-compiled code (which calls
 * norcroft_abi.c) and compare with gcc's SSE2 results from vectors.inc.
 * Output goes through semihosting; the last line is the summary.
 */
#include "kernel.h"
#include "vectors.inc"

extern void hl_write0(const char *s);

static void put_hex(unsigned long v)
{
  char buf[9];
  int i;
  for (i = 7; i >= 0; i--) {
    buf[i] = "0123456789abcdef"[v & 0xF];
    v >>= 4;
  }
  buf[8] = 0;
  hl_write0(buf);
}

static int is_nan_d(unsigned long hi, unsigned long lo)
{
  return ((hi >> 20) & 0x7FF) == 0x7FF && ((hi & 0xFFFFFUL) | lo) != 0;
}

static int is_nan_f(unsigned long w)
{
  return ((w >> 23) & 0xFF) == 0xFF && (w & 0x7FFFFFUL) != 0;
}

int main(void)
{
  unsigned long out[KERNEL_OUT_MAX];
  const unsigned long *v = vectors;
  unsigned long checks = 0, fails = 0;
  long k;
  int idx, w;
  const char *t;

  for (k = 0; k < N_VECTORS; k++) {
    const unsigned long *expect = v + KERNEL_IN;
    /* NaN payloads must match exactly unless an input is a NaN (then the
       operand order is the compiler's choice). */
    int nan_in = is_nan_d(v[0], v[1]) || is_nan_d(v[2], v[3]) ||
                 is_nan_f(v[4]) || is_nan_f(v[5]);
    kernel(v, out);
    for (t = kernel_types, idx = 0, w = 0; *t; t++, idx++) {
      int ok;
      if (*t == 'D') {
        ok = (out[w] == expect[w] && out[w + 1] == expect[w + 1]) ||
             (nan_in && is_nan_d(out[w], out[w + 1]) &&
              is_nan_d(expect[w], expect[w + 1]));
      } else if (*t == 'F') {
        ok = out[w] == expect[w] ||
             (nan_in && is_nan_f(out[w]) && is_nan_f(expect[w]));
      } else {
        ok = out[w] == expect[w];
      }
      checks++;
      if (!ok && fails++ < 20) {
        hl_write0("FAIL vector ");
        put_hex((unsigned long)k);
        hl_write0(" result ");
        put_hex((unsigned long)idx);
        hl_write0(" want ");
        put_hex(expect[w]);
        if (*t == 'D') put_hex(expect[w + 1]);
        hl_write0(" got ");
        put_hex(out[w]);
        if (*t == 'D') put_hex(out[w + 1]);
        hl_write0("\n");
      }
      w += (*t == 'D') ? 2 : 1;
    }
    v += KERNEL_IN + w;
  }
  hl_write0("armtest: checks ");
  put_hex(checks);
  hl_write0(" mismatches ");
  put_hex(fails);
  hl_write0("\n");
  return 0;
}
