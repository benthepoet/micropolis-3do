/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Where the map, overlays and histories live: initMapArrays in s_alloc.c
 * and NewPtr in w_stubs.c. */
#include "compare.h"

extern int ref_initMapArrays(void);
extern void initMapArrays(void);
extern char *ref_NewPtr(int), *NewPtr(int);

/* Twice: the second call keeps the map and allocates the rest again. */
static void
run_initMapArrays(void)
{
    int i;

    for (i = 0; i < 2; i++) {
        cmp_sync();
        ref_initMapArrays();
        initMapArrays();
        cmp_check("call", i, 0);
    }
}

static void
run_NewPtr(void)
{
    int size;

    for (size = 0; size < 300; size += 7) {
        char *a, *b;

        cmp_sync();
        a = ref_NewPtr(size);
        b = NewPtr(size);
        cmp_pointer("size", size, 0, a, b);
        cmp_check("size", size, 0);
    }
}

const CmpCase cases_alloc[] = {
    { "NewPtr", run_NewPtr },
    { "initMapArrays", run_initMapArrays },
    { 0, 0 }
};
