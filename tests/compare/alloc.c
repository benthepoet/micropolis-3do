/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Where the map, overlays and histories live: initMapArrays in s_alloc.c
 * and NewPtr in w_stubs.c. */
#include "compare.h"

extern int ref_initMapArrays(void);
extern void initMapArrays(void);
extern char *ref_NewPtr(int), *NewPtr(int);
extern unsigned short *ref_mapPtr, *mapPtr;
extern long ref_CityTime;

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

/* A case starts without the last one's memory, on both sides. */
static void
run_fresh(void)
{
    cmp_result("no map yet", 0, 0, ref_mapPtr == 0, mapPtr == 0);
    run_initMapArrays();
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
        /* From now on, a number that looks like an address. */
        ref_CityTime = (long)a;
    }
}

/* The map is set up before the sync, as the map functions' cases do. */
static void
run_NewPtr_after_map(void)
{
    char *a, *b;

    ref_initMapArrays();
    initMapArrays();
    cmp_sync();
    a = ref_NewPtr(5);
    b = NewPtr(5);
    cmp_pointer("after the map", 5, 0, a, b);
    cmp_check("after the map", 5, 0);
}

const CmpCase cases_alloc[] = {
    { "NewPtr", run_NewPtr },
    { "NewPtr", run_NewPtr_after_map },
    { "initMapArrays", run_initMapArrays },
    { "initMapArrays", run_fresh },
    { 0, 0 }
};
