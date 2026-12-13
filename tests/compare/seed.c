/* SPDX-License-Identifier: GPL-3.0-or-later */
/* RandomlySeedRand. The reference takes its seed from the driver's
 * seed_value (ref/patches/README.md, "Seed seam"), the port from
 * SeedValue. */
#include "compare.h"

extern unsigned long ref_rand__next;
extern unsigned long ref_driver__seed_value;
extern int ref_RandomlySeedRand(void);
extern void RandomlySeedRand(void);

int
SeedValue(void)
{
    return (int)ref_driver__seed_value;
}

static void
run_RandomlySeedRand(void)
{
    int i;

    for (i = 0; i < 2000; i++) {
        ref_driver__seed_value = cmp_random();
        ref_rand__next = cmp_random();
        cmp_sync();
        ref_RandomlySeedRand();
        RandomlySeedRand();
        cmp_check("seed", (long)ref_driver__seed_value, 0);
    }
}

const CmpCase cases_seed[] = {
    { "RandomlySeedRand", run_RandomlySeedRand },
    { 0, 0 }
};
