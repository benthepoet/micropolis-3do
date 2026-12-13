/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Time-slicing prototype (docs/TIMESLICE.md). The simulation runs in the
 * main task, unchanged. A second task of higher priority draws the
 * scrolling map from the live Map every SL_EVERY vertical blanks, so it
 * interrupts the simulation wherever it is. With SL_EVERY 0 it draws
 * nothing until the end, as the baseline. Results go to the debug output
 * and, when the run is over, to the screen.
 */
#include "types.h"
#include "kernel.h"
#include "task.h"
#include "debug.h"
#include "graphics.h"
#include "displayutils.h"
#include "timerutils.h"
#include "mapview.h"
#include "stdio.h"
#include "string.h"

#define FIELD 16684UL	/* one vertical blank, in us */

extern short *Map[120];

static ScreenContext sc;
static Item main_task;
static u32 ready;
static Item main_timer;
static unsigned long began;

/* Written by the display task, read once the run is over. */
static volatile unsigned long shown, late, worst_gap, worst_draw, sum_draw;
static volatile int stop;
static char result[8][40];
static int results;

static unsigned long
now(Item timer)
{
    u32 s, us;

    GetUSecTime(timer, &s, &us);
    return (unsigned long)s * 1000000UL + (unsigned long)us;
}

/* One line of results. The FZ-1 has no debug output. */
static void
line(const char *text)
{
    kprintf("timeslice: %s\n", text);
    if (results < 8)
        strncpy(result[results++], text, 36);
}

/* Both screens get the results, inside the safe area. */
static void
show_results(void)
{
    GrafCon gc;
    int i, k;

    memset(&gc, 0, sizeof gc);
    for (k = 0; k < 2; k++) {
        Rect all;

        all.rect_XLeft = all.rect_YTop = 0;
        all.rect_XRight = 320;
        all.rect_YBottom = 240;
        SetFGPen(&gc, MakeRGB15(0, 0, 4));
        FillRect(sc.sc_BitmapItems[k], &gc, &all);
        for (i = 0; i < results; i++) {
            MoveTo(&gc, 16, 24 + i * 12);
            DrawText8(&gc, sc.sc_BitmapItems[k], (const u8 *)result[i]);
        }
    }
    DisplayScreen(sc.sc_Screens[0], 0);
}

static void
display(void)
{
    Item vbl, timer;
    unsigned long t, last, gap;
    int cur, x, dx;

    /* A task can draw only on screens it made itself. The main task
     * waits meanwhile, because the runtime's malloc is not shared. */
    if (CreateBasicDisplay(&sc, DI_TYPE_DEFAULT, 2) < 0)
        kprintf("timeslice: no display\n");
    vbl = GetVBLIOReq();
    timer = GetTimerIOReq();
    SendSignal(main_task, ready);
    cur = 0;
    x = 0;
    dx = 4;
    last = 0;
    for (;;) {
        WaitVBL(vbl, 1);
        if (stop) {
            show_results();
            kprintf("timeslice: done\n");
            for (;;)
                WaitVBL(vbl, 60);
        }
        if (SL_EVERY == 0) {
            WaitVBL(vbl, 60);
            continue;
        }
        t = now(timer);
        if (last != 0) {
            gap = t - last;
            if (gap > worst_gap)
                worst_gap = gap;
            if (gap > SL_EVERY * FIELD + FIELD / 2)
                late++;
        }
        last = t;
        mv_draw(sc.sc_BitmapItems[cur], (const unsigned short *)Map[0], x, 600);
        DisplayScreen(sc.sc_Screens[cur], 0);
        cur = !cur;
        x += dx;
        if (x < 0 || x > MV_MAX_SX - 16) {
            dx = -dx;
            x += dx;
        }
        t = now(timer) - t;
        shown++;
        sum_draw += t;
        if (t > worst_draw)
            worst_draw = t;
        if (SL_EVERY > 1)
            WaitVBL(vbl, SL_EVERY - 1);
    }
}

/* The M0a speed test timed only SimFrame and MoveObjects. Tiles animate
 * outside them, in every frame. */
static unsigned long in_animate;

extern int animateTiles(void);

#if SL_FAST
extern unsigned short aniTile[];

/* animateTiles, two tiles at a time: most pairs have no ANIMBIT, and one
 * test passes over both. Each tile depends only on itself, so the order
 * doesn't matter. */
static void
fast_animate(void)
{
    static unsigned int next[1024];
    static int ready_table;
    unsigned int *p, *end, v;
    int i;

    if (!ready_table) {
        for (i = 0; i < 1024; i++)
            next[i] = aniTile[i];
        ready_table = 1;
    }
    p = (unsigned int *)Map[0];
    for (end = p + 120 * 100 / 2; p < end; p++) {
        v = *p;
        if (v & 0x08000800) {
            if (v & 0x08000000)
                v = (v & 0xfc00ffff) | next[v >> 16 & 1023] << 16;
            if (v & 0x0800)
                v = (v & 0xfffffc00) | next[v & 1023];
            *p = v;
        }
    }
}
#endif

int
sl_animateTiles(void)
{
    unsigned long t = now(main_timer);

#if SL_FAST
    fast_animate();
#else
    animateTiles();
#endif
    in_animate += now(main_timer) - t;
    return 0;
}

void
sl_start(void)
{
    const char *what;
    Item thread;

    main_timer = GetTimerIOReq();
    if (mv_init(&what) < 0)
        kprintf("timeslice: cannot load %s\n", what);
    main_task = KernelBase->kb_CurrentTask->t.n_Item;
    ready = AllocSignal(0);
    thread = CreateThread("display", 150, display, 4096);
    if (thread >= 0)
        WaitSignal(ready);
    else
        kprintf("timeslice: no display task, error %x\n", (int)thread);
    began = now(main_timer);
}

void
sl_report(int match, unsigned long sim_ms)
{
    char text[64];
    unsigned long t;

    t = (now(main_timer) - began) / 1000UL;
    line(match ? "MATCH" : "DIFFERENT");
    sprintf(text, "a picture every %d blanks, fast %d", SL_EVERY, SL_FAST);
    line(text);
    sprintf(text, "run took %lu ms", t);
    line(text);
    sprintf(text, "SimFrame+MoveObjects %lu ms", sim_ms);
    line(text);
    sprintf(text, "animateTiles %lu ms", in_animate / 1000UL);
    line(text);
    sprintf(text, "%lu pictures, %lu late", shown, late);
    line(text);
    sprintf(text, "longest gap %lu us", worst_gap);
    line(text);
    sprintf(text, "drawing avg %lu, worst %lu us",
            shown ? sum_draw / shown : 0UL, worst_draw);
    line(text);
    stop = 1;
}
