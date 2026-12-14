/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The timer, and the core's platform (core/platform_api.h), for the discs
 * that time the core: bench.c and loadtest.c. */
#include "types.h"
#include "kernel.h"
#include "debug.h"
#include "mem.h"
#include "timerutils.h"

#include "benchmem.h"

static Item timer;

void bench_start(void)
{
    timer = GetTimerIOReq();
}

unsigned long now_us(void)
{
    u32 s = 0, us = 0;

    GetUSecTime(timer, &s, &us);
    return (unsigned long)s * 1000000UL + (unsigned long)us;
}

int SeedValue(void)
{
    return 1;
}

static void *get_mem(int size, u32 type)
{
    void *p = AllocMem((s32)size, type);

    if (p == NULL)
        kprintf("bench: out of memory\n");
    return p;
}

void *MemAllocZero(int size)
{
    return get_mem(size, MEMTYPE_ANY | MEMTYPE_FILL);
}

void *MemAlloc(int size)
{
    return get_mem(size, MEMTYPE_ANY);
}

/* Nothing here frees memory for good. */
void MemFree(void *p)
{
    (void)p;
}
