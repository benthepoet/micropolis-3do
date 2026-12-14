/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Does the core work on the FZ-1 when the compiler loads 16-bit values
 * with one instruction (docs/OPTIMIZATIONS.md, item 1), and how much faster
 * is it? Runs three cities, compares each with the PC's checksum
 * (loadtest.h, made by the Makefile), and shows the result and the time.
 * There are two discs, one with the option and one without. README.md says
 * how to run them. */
#include "types.h"
#include "kernel.h"
#include "debug.h"
#include "blockfile.h"
#include "displayutils.h"
#include "event.h"
#include "graphics.h"
#include "mem.h"
#include "stdio.h"
#include "string.h"

#include "benchmem.h"
#include "city.h"
#include "loadtest.h"            /* STEPS and EXPECTED */

static const struct {
    const char *file, *name;
    unsigned long want;
} runs[] = { EXPECTED };
#define RUNS ((int)(sizeof runs / sizeof runs[0]))

static ScreenContext sc;
static int row;

static void line(const char *text)
{
    GrafCon gc;

    memset(&gc, 0, sizeof gc);
    SetFGPen(&gc, MakeRGB15(31, 31, 31));
    SetBGPen(&gc, MakeRGB15(0, 0, 8));
    MoveTo(&gc, 24, 24 + 12 * row);
    DrawText8(&gc, sc.sc_BitmapItems[0], (const u8 *)text);
    row++;
    kprintf("loadtest: %s\n", text);
}

/* 1 if the city ends as on the PC. */
static int run(int n)
{
    char text[64];
    s32 size = 0;
    unsigned long t, got;
    long i;
    void *data = LoadFile((char *)runs[n].file, &size, MEMTYPE_ANY);

    if (data == NULL || size != CITY_BYTES) {
        line("Can't load the city");
        return 0;
    }
    city_load((const unsigned char *)data);
    UnloadFile(data);
    t = now_us();
    for (i = 0; i < STEPS; i++)
        city_step();
    t = now_us() - t;
    got = city_checksum();
    sprintf(text, "%s %s", runs[n].name,
            got == runs[n].want ? "MATCH" : "DIFFERENT");
    line(text);
    sprintf(text, "  %lu us a step", t / STEPS);
    line(text);
    if (got != runs[n].want) {
        sprintf(text, "  %08lx, not %08lx", got, runs[n].want);
        line(text);
    }
    return got == runs[n].want;
}

int main(int argc, char **argv)
{
    GrafCon gc;
    Rect all;
    Item vbl;
    int n, good = 0;

    (void)argc;
    (void)argv;
    bench_start();
    vbl = GetVBLIOReq();
    if (CreateBasicDisplay(&sc, DI_TYPE_DEFAULT, 1) < 0) {
        kprintf("loadtest: no display\n");
        return 1;
    }
    memset(&gc, 0, sizeof gc);
    SetFGPen(&gc, MakeRGB15(0, 0, 8));
    all.rect_XLeft = all.rect_YTop = 0;
    all.rect_XRight = 320;
    all.rect_YBottom = 240;
    FillRect(sc.sc_BitmapItems[0], &gc, &all);
    DisplayScreen(sc.sc_Screens[0], 0);

    line(ONE_LOAD ? "16-bit loads: ONE instruction"
                  : "16-bit loads: as now");
    line("About a minute for each city");
    city_init();
    for (n = 0; n < RUNS; n++)
        good += run(n);
    line(good == RUNS ? "Finished: ALL MATCH" : "Finished: DIFFERENT");
    for (;;)
        WaitVBL(vbl, 60);
}
