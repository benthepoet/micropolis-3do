/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The self-test's case for a static function of the original's: s_fileio.c's
 * _half_swap_longs, compiled again (selftest.sh), not core/'s. */
#include "compare.h"

#define LONGS 8

extern void ref__half_swap_longs(long *, int), _half_swap_longs(long *, int);

static void
run_half_swap_longs(void)
{
    long ref[LONGS], port[LONGS];
    int i, k;

    for (i = 0; i < 100; i++) {
        for (k = 0; k < LONGS; k++)
            ref[k] = port[k] = (long)cmp_random();
        cmp_sync();
        ref__half_swap_longs(ref, i % (LONGS + 1));
        _half_swap_longs(port, i % (LONGS + 1));
        for (k = 0; k < LONGS; k++)
            cmp_result("swapped", i, k, ref[k], port[k]);
        cmp_check("try", i, 0);
    }
}

const CmpCase cases_selftest_static[] = {
    { "_half_swap_longs", run_half_swap_longs },
    { 0, 0 }
};
