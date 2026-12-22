/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Preview disc: a city running on screen, with the port's main loop and
 * its moving sprites (city.c). README.md says what is missing.
 *
 * As docs/TIMESLICE.md: this task runs the city, and a second task of
 * higher priority owns the screens and the controller. It draws from the
 * live map 30 times a second while the view moves and 20 otherwise, and
 * never writes to the city. The sprites it draws are a copy the city task
 * makes after every frame. The status lines are M1's (platform/m1).
 */
#include "types.h"
#include "kernel.h"
#include "task.h"
#include "debug.h"
#include "blockfile.h"
#include "controlpad.h"
#include "displayutils.h"
#include "event.h"
#include "graphics.h"
#include "mem.h"
#include "operror.h"
#include "string.h"
#include "stdio.h"
#include "timerutils.h"

#include "mapview.h"
#include "spriteview.h"
#include "anim.h"
#include "city.h"

/* For check.sh: stop after this many frames, print the checksum, and
 * show only the map, from CHECK_SX, CHECK_SY. 0 plays. */
#ifndef STOP_AFTER
#define STOP_AFTER 0
#endif
/* For measuring (README.md): log the time the map and its sprites take to
 * draw, every 500 pictures. 1 with the sprites, 2 without them, 3 with
 * the most there can be: 16 of the 48-pixel monster, all on screen. */
#ifndef DRAW_LOG
#define DRAW_LOG 0
#endif
#if STOP_AFTER
#include "animsum.h"
#endif

static const struct {
    const char *file, *name;
    int sx, sy;                  /* where the view starts */
} cities[] = {
    { "cities/deadwood.cty", "Deadwood", 1600, 1200 },
    { "cities/yokohama.cty", "Yokohama", 944, 1360 },
    { "cities/happisle.cty", "Happy Isle", 416, 912 },
    { "cities/med_isle.cty", "Medieval Isle", 1200, 976 },
    { "cities/wetcity.cty", "Wet City", 1168, 752 },
    { "cities/kobe.cty", "Kobe", 1040, 1168 }
};
#define NCITIES ((int)(sizeof cities / sizeof cities[0]))

static const char *const months[12] = {
    "Jan", "Feb", "Mar", "Apr", "May", "Jun",
    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
};

#define SAFE_X 16
#define SAFE_Y 16
#define ROW_H 10
#define ST_ROWS 4
#define ST_W (36 * 8)                /* the cel's width */
#define ST_BW 320                    /* the bitmap's (docs/DRAWING.md) */
#define ST_H (ST_ROWS * ROW_H)
#define ST_EVERY 8                   /* pictures between redraws */

static ScreenContext sc;
static u16 *st_buf;
static Item st_bm = -1;
static CCB st_cel;
static char st_text[ST_ROWS][64];    /* what the bitmap shows */

static Item main_task;
static u32 ready;

/* The city task writes these and the display task reads them. The
 * display can interrupt the city anywhere, so it ignores them while
 * writing is 1. That is enough only because the display has the higher
 * priority: the city never runs while the display is reading. */
static volatile int writing;
static CityFacts facts;
static CitySprite sprites[SHOWN_SPRITES];
static int nsprites;
static unsigned long step_us;
static volatile int loading;
static const char *volatile broken;

/* What moves the animated tiles on screen: the simulation, one frame a step,
 * or the display's own clock, one frame every so many blanks (anim.h). The
 * check's disc holds the clock at CHECK_FRAME. */
static const struct {
    int blanks;
    const char *name;
} clocks[] = { { 6, "10/s" }, { 3, "20/s" }, { 0, "city" } };
#define NCLOCKS ((int)(sizeof clocks / sizeof clocks[0]))
#define BY_CITY (NCLOCKS - 1)

/* The display task writes these and the city task reads them. */
static volatile int wanted, paused;

static unsigned long now_us(Item timer)
{
    u32 s = 0, us = 0;

    GetUSecTime(timer, &s, &us);
    return (unsigned long)s * 1000000UL + (unsigned long)us;
}

/* The core's platform (core/platform_api.h). Blocks start with their
 * size, which FreeMem wants back. */
int SeedValue(void)
{
    return 1;
}

static Item city_vbl;

static void idle(void)
{
    for (;;)
        WaitVBL(city_vbl, 60);
}

static void stop_with(const char *what)
{
    kprintf("preview: %s\n", what);
    broken = what;
    idle();
}

static void *get_mem(int size, u32 type)
{
    s32 *p = (s32 *)AllocMem((s32)size + 8, type);

    if (p == NULL)
        stop_with("out of memory");
    p[0] = (s32)size + 8;
    return p + 2;
}

void *MemAllocZero(int size)
{
    return get_mem(size, MEMTYPE_ANY | MEMTYPE_FILL);
}

void *MemAlloc(int size)
{
    return get_mem(size, MEMTYPE_ANY);
}

void MemFree(void *p)
{
    s32 *block = (s32 *)p - 2;

    FreeMem(block, block[0]);
}

static int st_init(void)
{
    st_buf = (u16 *)AllocMem((s32)ST_BW * ST_H * 2, MEMTYPE_VRAM | MEMTYPE_FILL);
    if (st_buf == NULL) {
        printf("preview: AllocMem for the status bitmap failed\n");
        return -1;
    }
    st_bm = CreateBitmapVA(CBM_TAG_WIDTH, (u32)ST_BW, CBM_TAG_HEIGHT, (u32)ST_H,
                           CBM_TAG_BUFFER, (u32)st_buf, CBM_TAG_DONE);
    if (st_bm < 0) {
        printf("preview: CreateBitmap failed: ");
        PrintfSysErr(st_bm);
        return -1;
    }
    memset(&st_cel, 0, sizeof st_cel);
    st_cel.ccb_Flags = CCB_LAST | CCB_NPABS | CCB_SPABS | CCB_PPABS |
                       CCB_LDSIZE | CCB_LDPRS | CCB_LDPPMP | CCB_CCBPRE |
                       CCB_YOXY | CCB_ACW | CCB_ACCW | CCB_ACE | CCB_NOBLK;
    st_cel.ccb_SourcePtr = (CelData *)st_buf;
    st_cel.ccb_XPos = (Coord)(SAFE_X * 65536L);
    st_cel.ccb_YPos = (Coord)(SAFE_Y * 65536L);
    st_cel.ccb_HDX = 1 << 20;
    st_cel.ccb_VDY = 1 << 16;
    st_cel.ccb_PIXC = 0x1F001F00;
    st_cel.ccb_PRE0 = PRE0_LINEAR | PRE0_BPP_16 |
                      ((ST_H / 2 - PRE0_VCNT_PREFETCH) << PRE0_VCNT_SHIFT);
    st_cel.ccb_PRE1 = PRE1_LRFORM | PRE1_TLLSB_PDC0 |
                      ((ST_BW - PRE1_WOFFSET_PREFETCH) << PRE1_WOFFSET10_SHIFT) |
                      ((ST_W - PRE1_TLHPCNT_PREFETCH) << PRE1_TLHPCNT_SHIFT);
    st_cel.ccb_Width = ST_W;
    st_cel.ccb_Height = ST_H;
    return 0;
}

/* Draw the rows that changed (docs/DRAWING.md, section 2). */
static void st_redraw(char rows[ST_ROWS][64])
{
    GrafCon gc;
    int i;

    memset(&gc, 0, sizeof gc);
    for (i = 0; i < ST_ROWS; i++) {
        if (strcmp(rows[i], st_text[i]) == 0)
            continue;
        memset(st_buf + (long)i * ROW_H * ST_BW, 0, (size_t)ST_BW * ROW_H * 2);
        SetFGPen(&gc, MakeRGB15(31, 31, 31));
        SetBGPen(&gc, MakeRGB15(1, 1, 1));
        MoveTo(&gc, 0, i * ROW_H);
        DrawText8(&gc, st_bm, (const u8 *)rows[i]);
        strcpy(st_text[i], rows[i]);
    }
}

static void status(char rows[ST_ROWS][64], int city, unsigned long draw_us,
                   int clock)
{
    sprintf(rows[0], "%d/%d %s%s", city + 1, NCITIES, cities[city].name,
            loading ? " (loading)" : paused ? " (paused)" : "");
    if (broken != NULL)
        sprintf(rows[0], "Stopped: %s", broken);
    if (!writing) {
        sprintf(rows[1], "%s %d", months[facts.month], facts.year);
        sprintf(rows[2], "People %ld", facts.people);
        sprintf(rows[3], "Step %lu ms, worst %lu.%lu ms, B %s", step_us / 1000UL,
                draw_us / 1000UL, draw_us % 1000UL / 100UL, clocks[clock].name);
    }
}

static int clamp(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

/* The view that puts sprite *next in the middle of the screen, and the
 * one after it next time. */
static void to_sprite(const SvSprite *list, int n, int *next, int *sx,
                      int *sy)
{
    if (n == 0)
        return;
    *next %= n;
    *sx = clamp(list[*next].x + 24 - MV_SCREEN_W / 2, MV_MIN_SX, MV_MAX_SX);
    *sy = clamp(list[*next].y + 24 - MV_SCREEN_H / 2, MV_MIN_SY, MV_MAX_SY);
    kprintf("preview: view %d %d\n", *sx, *sy);
    (*next)++;
}

static void display(void)
{
    static char rows[ST_ROWS][64];
    static SvSprite seen[SV_MAX];
    int nseen = 0, next = 0, i;
#if STOP_AFTER
    int every_type = 0;
#endif
    Item vbl, timer;
    unsigned long t, worst = 0, shown_worst = 0, since = 0;
    int cur = 0, city = 0, show = STOP_AFTER == 0, count = ST_EVERY;
    int sx = cities[0].sx, sy = cities[0].sy;
    int clock = STOP_AFTER == 0 ? 0 : BY_CITY, blanks = 0, wait;
    u32 held = 0;

#if STOP_AFTER
    sx = CHECK_SX;
    sy = CHECK_SY;
#endif
    /* A task can draw only on screens it made itself. */
    if (CreateBasicDisplay(&sc, DI_TYPE_DEFAULT, 2) < 0) {
        kprintf("preview: no display\n");
        return;
    }
    vbl = GetVBLIOReq();
    timer = GetTimerIOReq();
    if (vbl < 0 || timer < 0 || InitControlPad(1) < 0 || st_init() < 0) {
        kprintf("preview: display start failed\n");
        return;
    }
    SendSignal(main_task, ready);
    since = now_us(timer);
    for (;;) {
        Item bm = sc.sc_BitmapItems[cur];
        u32 buttons = 0, pressed;
        int step, ox = sx, oy = sy;

        if (DoControlPad(1, &buttons, ControlUp | ControlDown | ControlLeft |
                         ControlRight | ControlA | ControlB) < 0)
            buttons = 0;
        pressed = buttons & ~held;
        held = buttons;
        /* M1's speed: 4 pixels a blank, or 16 with A. */
        step = (buttons & ControlA) ? 32 : 8;
        if (buttons & ControlLeft)
            sx -= step;
        if (buttons & ControlRight)
            sx += step;
        if (buttons & ControlUp)
            sy -= step;
        if (buttons & ControlDown)
            sy += step;
        if (pressed & (ControlLeftShift | ControlRightShift)) {
            city = (city + ((pressed & ControlRightShift) ? 1 : NCITIES - 1)) %
                   NCITIES;
            sx = cities[city].sx;
            sy = cities[city].sy;
            wanted = city;
        }
        sx = clamp(sx, MV_MIN_SX, MV_MAX_SX);
        sy = clamp(sy, MV_MIN_SY, MV_MAX_SY);
        if (pressed & ControlB)
            clock = (clock + 1) % NCLOCKS;
        if (pressed & ControlC)
            show = !show;
        if (pressed & ControlStart)
            paused = !paused;
        if (!writing) {
            nseen = nsprites < SV_MAX ? nsprites : SV_MAX;
            for (i = 0; i < nseen; i++) {
                seen[i].x = sprites[i].x;
                seen[i].y = sprites[i].y;
                seen[i].type = sprites[i].type;
                seen[i].frame = sprites[i].frame;
            }
        }
        if (pressed & ControlX)
            to_sprite(seen, nseen, &next, &sx, &sy);
#if STOP_AFTER
        /* For check.sh: A shows one sprite of every type, the last half
         * off the screen's left edge, in place of the city's. */
        if (pressed & ControlA)
            every_type = 1;
        if (every_type) {
            for (nseen = 0; nseen < 9; nseen++) {
                seen[nseen].type = nseen % 8 + 1;
                seen[nseen].frame = 1 + nseen % 3;
                seen[nseen].x = sx + nseen % 4 * 72 + 8;
                seen[nseen].y = sy + nseen / 4 * 80 + 8;
                if (nseen == 8)
                    seen[nseen].x = sx - 20;
                if (every_type == 1)
                    /* kprintf prints at most three values properly. */
                    kprintf("preview: sprite %d %d %d\n",
                            seen[nseen].type * 100 + seen[nseen].frame,
                            seen[nseen].x, seen[nseen].y);
            }
            every_type = 2;
        }
#endif
#if DRAW_LOG == 3
        for (nseen = 0; nseen < SHOWN_SPRITES; nseen++) {
            seen[nseen].x = sx + (nseen % 6) * 50;
            seen[nseen].y = sy + (nseen / 6) * 70;
            seen[nseen].type = 5;
            seen[nseen].frame = 1 + nseen;
        }
#endif

        t = now_us(timer);
        if (clock == BY_CITY)
            mv_animate(NULL, 0);
        else
            mv_animate(&anim,
                       STOP_AFTER != 0 ? CHECK_FRAME
                                       : blanks / clocks[clock].blanks);
        mv_follow(DRAW_LOG == 2 ? NULL : sv_cels(seen, nseen, sx, sy));
        mv_draw(bm, city_map(), sx, sy);
#if DRAW_LOG
        {
            static unsigned long sum, most;
            static int pictures, cels;
            unsigned long d = now_us(timer) - t;
            CCB *c;

            sum += d;
            if (d > most)
                most = d;
            for (c = sv_cels(seen, nseen, sx, sy); c != NULL; c = c->ccb_NextPtr)
                cels++;
            if (++pictures == 500) {
                kprintf("preview: draw average %lu worst %lu us\n", sum / 500UL, most);
                kprintf("preview: sprites on screen %d in 500, drawn %d\n", cels, DRAW_LOG != 2);
                sum = most = 0;
                pictures = cels = 0;
            }
        }
#endif
        if (show) {
            if (++count >= ST_EVERY) {
                status(rows, city, shown_worst, clock);
                st_redraw(rows);
                count = 0;
            }
            DrawCels(bm, &st_cel);
        }
        DisplayScreen(sc.sc_Screens[cur], 0);
        cur = !cur;
        t = now_us(timer) - t;
        if (t > worst)
            worst = t;
        if (now_us(timer) - since >= 1000000UL) {
            shown_worst = worst;
            worst = 0;
            since = now_us(timer);
        }
        wait = sx != ox || sy != oy ? 2 : 3;
        /* Pausing the city holds its animation too. */
        if (!paused)
            blanks = (blanks + wait) % (6 * ANIM_FRAMES);
        WaitVBL(vbl, wait);
    }
}

static void load(int n)
{
    s32 size = 0;
    void *data = LoadFile((char *)cities[n].file, &size, MEMTYPE_ANY);

    if (data == NULL || size != CITY_BYTES)
        stop_with(cities[n].file);
    city_load((const unsigned char *)data);
    UnloadFile(data);
}

static void publish(unsigned long us)
{
    writing = 1;
    city_facts(&facts);
    step_us = us;
    writing = 0;
}

static void publish_sprites(void)
{
    writing = 1;
    nsprites = city_sprites(sprites, SHOWN_SPRITES);
    writing = 0;
}

int main(int argc, char **argv)
{
    const char *what;
    void *strings;
    s32 strings_size = 0;
    Item timer, thread;
    unsigned long began;
    long done = 0;
    int city = 0;

    (void)argc;
    (void)argv;
    timer = GetTimerIOReq();
    city_vbl = GetVBLIOReq();
    if (mv_init(&what) < 0 || sv_init(&what) < 0) {
        kprintf("preview: can't load %s\n", what);
        return 1;
    }
    city_init();
    strings = LoadFile("res/stri.301", &strings_size, MEMTYPE_ANY);
    if (strings == NULL) {
        kprintf("preview: can't load res/stri.301\n");
        return 1;
    }
    city_strings(301, (char *)strings, (long)strings_size);
    anim_init();
    loading = 1;
    main_task = KernelBase->kb_CurrentTask->t.n_Item;
    ready = AllocSignal(0);
    thread = CreateThread("display", 150, display, 8192);
    if (thread < 0) {
        kprintf("preview: no display task, error %x\n", (int)thread);
        return 1;
    }
    WaitSignal(ready);
    load(city);
    publish(0);
    publish_sprites();
    loading = 0;
    began = now_us(timer);
    for (;;) {
        if (wanted != city) {
            if (STOP_AFTER != 0)
                kprintf("preview: switch after %ld frames\n", done);
            loading = 1;
            city = wanted;
            load(city);
            publish(0);
            publish_sprites();
            loading = 0;
            done = 0;
            began = now_us(timer);
        }
        if (paused) {
            while (paused && wanted == city)
                WaitVBL(city_vbl, 1);
            began = now_us(timer);
            continue;
        }
        /* Frames are counted, never timed, but they aren't spaced out
         * as docs/TIMEBASE.md says: this runs them one after another, at
         * the fastest speed. */
        city_step();
        publish_sprites();
        if (++done % 16 == 0) {
            unsigned long t = now_us(timer);

            publish((t - began) / 16UL);
            began = t;
        }
        if (STOP_AFTER != 0 && done == STOP_AFTER) {
            kprintf("preview: checksum %lx\n", city_checksum());
#if STOP_AFTER
            kprintf("preview: shown %lx\n", anim_sum(city_map()));
#endif
            idle();
        }
    }
}
