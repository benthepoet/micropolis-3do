/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Times the ported core on the preview's city, with nothing drawn:
 *   container/run.sh make -C platform/preview bench    # in Opera
 * It prints to the debug port: each phase of a step (docs/TIMEBASE.md),
 * without animateTiles, and animateTiles on its own. */
#include "types.h"
#include "kernel.h"
#include "debug.h"
#include "blockfile.h"
#include "event.h"
#include "mem.h"
#include "timerutils.h"

#include "city.h"

/* core/sim.h and the SDK each define offsetof. */
extern short Fcycle;
extern void animateTiles(void);
extern void PTLScan(void);
extern void PopDenScan(void);
extern void CrimeScan(void);
extern void FireAnalysis(void);
extern void DoSmooth(void);
extern void DoSmooth2(void);
extern void SmoothTerrain(void);
extern void ClrTemArray(void);
extern void DistIntMarket(void);

#define STEPS 5120               /* 320 rounds of the 16 phases */
#define REPEAT 64

static Item timer;

static unsigned long now_us(void)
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

/* The time one call of fn takes, at the end of the run. These change the
 * city, so they come after the steps. */
static void part(const char *file, const char *name, void (*fn)(void))
{
    unsigned long t = now_us();
    int i;

    for (i = 0; i < REPEAT / 8; i++)
        fn();
    t = (now_us() - t) / (REPEAT / 8);
    kprintf("bench: %s %s %d us\n", file, name, (int)t);
}

static void bench(const char *file)
{
    static unsigned long sum[16], worst[16];
    unsigned long t, animate, steps = 0;
    s32 size = 0;
    void *data = LoadFile((char *)file, &size, MEMTYPE_ANY);
    int i;

    if (data == NULL || size != CITY_BYTES) {
        kprintf("bench: can't load %s\n", file);
        return;
    }
    city_load((const unsigned char *)data);
    UnloadFile(data);
    t = now_us();
    for (i = 0; i < REPEAT; i++)
        animateTiles();
    animate = (now_us() - t) / REPEAT;
    kprintf("bench: %s animateTiles at the start %d us\n", file, (int)animate);
    for (i = 0; i < 16; i++)
        sum[i] = worst[i] = 0;
    for (i = 0; i < STEPS; i++) {
        int phase = (Fcycle + 1) & 15;

        t = now_us();
        city_step();
        t = now_us() - t;
        steps += t;
        sum[phase] += t;
        if (t > worst[phase])
            worst[phase] = t;
    }
    t = now_us();
    for (i = 0; i < REPEAT; i++)
        animateTiles();
    animate = (now_us() - t) / REPEAT;
    for (i = 0; i < 16; i++)
        /* kprintf prints at most three values properly. */
        kprintf("bench: phase %d average %d worst %d us\n", i,
                (int)(sum[i] / (STEPS / 16)) - (int)animate,
                (int)worst[i] - (int)animate);
    kprintf("bench: %s animateTiles at the end %d us\n", file, (int)animate);
    kprintf("bench: %s step average %d us\n", file, (int)(steps / STEPS));
    part(file, "PTLScan", PTLScan);
    part(file, "PopDenScan", PopDenScan);
    part(file, "CrimeScan", CrimeScan);
    part(file, "FireAnalysis", FireAnalysis);
    part(file, "DoSmooth", DoSmooth);
    part(file, "DoSmooth2", DoSmooth2);
    part(file, "SmoothTerrain", SmoothTerrain);
    part(file, "ClrTemArray", ClrTemArray);
    part(file, "DistIntMarket", DistIntMarket);
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    timer = GetTimerIOReq();
    city_init();
    {
        s32 size = 0;
        void *strings = LoadFile("res/stri.301", &size, MEMTYPE_ANY);

        if (strings == NULL) {
            kprintf("bench: can't load res/stri.301\n");
            return 1;
        }
        city_strings(301, (char *)strings, (long)size);
    }
    bench("cities/kobe.cty");
    bench("cities/deadwood.cty");
    kprintf("bench: done\n");
    for (;;)
        ;
}
