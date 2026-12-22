/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The game on the 3DO (README.md): a living city, with its animated tiles
 * and its moving sprites. Tools, screens and sound come later.
 *
 * As docs/TIMESLICE.md: this task runs the city (live.c), and a second task
 * of higher priority owns the screens and the controller. That one draws
 * from the live map, never writes to the city, and asks for everything else
 * through a queue. The city's task takes requests between two frames, where
 * a test script's inputs land.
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
#include "string.h"
#include "stdio.h"
#include "timerutils.h"

#include "../video/mapview.h"
#include "../video/spriteview.h"
#include "../video/anim.h"
#include "../game/game.h"
#include "host.h"
#include "live.h"
#include "pace.h"

#define CITY_BYTES 27120L

/* platform/runner/statehash.h, whose <stdio.h> isn't the 3DO's. */
extern unsigned long state_hash(void);

static const char *const months[12] = {
    "Jan", "Feb", "Mar", "Apr", "May", "Jun",
    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
};
static const char *const speeds[5] = {
    "Super Slow", "Slow", "Normal", "Fast", "Super Fast"
};
/* Blanks between two pictures: while the view moves, and while it doesn't.
 * The owner chooses (docs/TIMESLICE.md, "How often to draw"). */
static const struct {
    int moving, still;
    const char *name;
} rates[] = {
    { 2, 3, "30 a second, 20 still" },
    { 3, 3, "20 a second" },
    { 2, 4, "30 a second, 15 still" },
    { 4, 4, "15 a second" }
};
#define NRATES ((int)(sizeof rates / sizeof rates[0]))
#define ANIM_BLANKS 6                /* an animated tile's frame: 10 a second */

/* A test's disc has check.txt (playcheck.py): one line of numbers, in this
 * order. The city runs to a frame and stops there, and the screen shows only
 * the map, from sx, sy, with the animation held at tick. */
static struct {
    int place;
    unsigned long seed;
    int frame;
    int sx, sy, tick;
    int disaster, at;                /* a disaster after frame at, or -1 */
} check;
static int checking;

static Item main_task;
static u32 ready;

/* ---- between the two tasks ---------------------------------------------- */

/* The city's task writes these and the display's reads them. The display can
 * interrupt the city anywhere, so it keeps its last copy while writing is 1.
 * That is enough only because the display has the higher priority: the city
 * never runs while the display is reading. */
static volatile int writing;
static LiveShown shown;
static unsigned long frame_us, frame_worst;
static int frames_a_second;
static volatile int loading, held;
static const char *volatile broken;

/* The display's task adds requests at asked, and the city's takes them at
 * taken. */
#define QUEUE 16
static struct { int kind, arg; } queue[QUEUE];
static volatile int asked, taken;
static volatile int menu_open;       /* the city holds */

static void ask(int kind, int arg)
{
    int next = (asked + 1) % QUEUE;

    if (next == taken)
        return;                      /* 15 are waiting already */
    queue[asked].kind = kind;
    queue[asked].arg = arg;
    asked = next;
}

static unsigned long now_us(Item timer)
{
    u32 s = 0, us = 0;

    GetUSecTime(timer, &s, &us);
    return (unsigned long)s * 1000000UL + (unsigned long)us;
}

/* ---- the text ----------------------------------------------------------- */

#define SAFE_X 16
#define SAFE_Y 16
#define ROW_H 10
#define ROWS 4                       /* of the status */
#define MENU_ROWS 6
#define ST_W (36 * 8)                /* the cel's width */
#define ST_BW 320                    /* the bitmap's (docs/DRAWING.md) */
#define ST_H (MENU_ROWS * ROW_H)
#define ST_EVERY 8                   /* pictures between two readings */

static ScreenContext sc;
static u16 *st_buf;
static Item st_bm = -1;
static CCB st_cel;
static char st_text[MENU_ROWS][64];  /* what the bitmap shows */

static int st_init(void)
{
    st_buf = (u16 *)AllocMem((s32)ST_BW * ST_H * 2, MEMTYPE_VRAM | MEMTYPE_FILL);
    if (st_buf == NULL)
        return -1;
    st_bm = CreateBitmapVA(CBM_TAG_WIDTH, (u32)ST_BW, CBM_TAG_HEIGHT, (u32)ST_H,
                           CBM_TAG_BUFFER, (u32)st_buf, CBM_TAG_DONE);
    if (st_bm < 0)
        return -1;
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
    st_cel.ccb_PRE1 = PRE1_LRFORM | PRE1_TLLSB_PDC0 |
                      ((ST_BW - PRE1_WOFFSET_PREFETCH) << PRE1_WOFFSET10_SHIFT) |
                      ((ST_W - PRE1_TLHPCNT_PREFETCH) << PRE1_TLHPCNT_SHIFT);
    st_cel.ccb_Width = ST_W;
    return 0;
}

/* Draws up to most of the rows that changed (docs/DRAWING.md, section 2). */
static void st_redraw(char rows[MENU_ROWS][64], int nrows, int most)
{
    GrafCon gc;
    int i;

    memset(&gc, 0, sizeof gc);
    st_cel.ccb_PRE0 = PRE0_LINEAR | PRE0_BPP_16 |
                      ((nrows * ROW_H / 2 - PRE0_VCNT_PREFETCH) << PRE0_VCNT_SHIFT);
    st_cel.ccb_Height = nrows * ROW_H;
    for (i = 0; i < nrows && most > 0; i++) {
        if (strcmp(rows[i], st_text[i]) == 0)
            continue;
        memset(st_buf + (long)i * ROW_H * ST_BW, 0, (size_t)ST_BW * ROW_H * 2);
        SetFGPen(&gc, MakeRGB15(31, 31, 31));
        SetBGPen(&gc, MakeRGB15(1, 1, 1));
        MoveTo(&gc, 0, i * ROW_H);
        DrawText8(&gc, st_bm, (const u8 *)rows[i]);
        strcpy(st_text[i], rows[i]);
        most--;
    }
}

static void status_rows(char rows[MENU_ROWS][64], int place,
                        const LiveShown *now, unsigned long draw_us, int rate)
{
    char people[16];

    sprintf(rows[0], "%s, %s %d%s", live_places[place].name,
            months[now->month], now->year,
            loading ? " (loading)" : now->lost ? " (lost)" :
            now->stopped ? " (paused)" : "");
    if (broken != NULL)
        sprintf(rows[0], "Stopped: %.40s", broken);
    if (now->people < 0)
        strcpy(people, "not counted");
    else
        sprintf(people, "%ld", now->people);
    sprintf(rows[1], "Funds %ld, people %s", now->funds, people);
    sprintf(rows[2], "Frame %lu ms, worst %lu, %d a second",
            frame_us / 1000UL, frame_worst / 1000UL, frames_a_second);
    sprintf(rows[3], "Drawing %lu.%lu ms worst, %d/%d",
            draw_us / 1000UL, draw_us % 1000UL / 100UL,
            60 / rates[rate].moving, 60 / rates[rate].still);
}

/* ---- the menu ------------------------------------------------------------ */

/* It stands in for the game's own menu, and goes when that is built. */
#define M_PLACE 0
#define M_SPEED 1
#define M_DISASTER 2
#define M_RATE 3
#define M_PAUSE 4
#define M_ENTRIES 5

static struct {
    int entry, place, speed, disaster, rate;
} menu = { 0, 0, 2, 0, 0 };

static void menu_rows(char rows[MENU_ROWS][64], int stopped)
{
    int i;

    sprintf(rows[M_PLACE], "  City: %s", live_places[menu.place].name);
    sprintf(rows[M_SPEED], "  Speed: %s", speeds[menu.speed]);
    sprintf(rows[M_DISASTER], "  Disaster: %s", live_disasters[menu.disaster]);
    sprintf(rows[M_RATE], "  Pictures: %s", rates[menu.rate].name);
    sprintf(rows[M_PAUSE], "  Pause: %s", stopped ? "yes" : "no");
    strcpy(rows[M_ENTRIES], "Left, right: change. A: do. P: back");
    for (i = 0; i < M_ENTRIES; i++)
        if (i == menu.entry)
            rows[i][0] = '*';
}

static int turn(int v, int by, int n)
{
    return (v + by + n) % n;
}

/* Returns 1 if a new place was asked for. */
static int menu_keys(u32 pressed, int stopped)
{
    int by = (pressed & ControlRight) ? 1 : (pressed & ControlLeft) ? -1 : 0;

    if (pressed & ControlDown)
        menu.entry = turn(menu.entry, 1, M_ENTRIES);
    if (pressed & ControlUp)
        menu.entry = turn(menu.entry, -1, M_ENTRIES);
    switch (menu.entry) {
    case M_PLACE:
        menu.place = turn(menu.place, by, live_nplaces);
        if (pressed & ControlA) {
            loading = 1;
            ask(LIVE_PLACE, menu.place);
            menu_open = 0;
            return 1;
        }
        break;
    case M_SPEED:
        if (by != 0) {
            menu.speed = turn(menu.speed, by, 5);
            ask(LIVE_PRIORITY, menu.speed);
        }
        break;
    case M_DISASTER:
        menu.disaster = turn(menu.disaster, by, live_ndisasters);
        if (pressed & ControlA) {
            ask(LIVE_DISASTER, menu.disaster);
            menu_open = 0;
        }
        break;
    case M_RATE:
        menu.rate = turn(menu.rate, by, NRATES);
        break;
    case M_PAUSE:
        if (by != 0 || (pressed & ControlA))
            ask(LIVE_PAUSE, !stopped);
        break;
    }
    return 0;
}

/* ---- the display's task --------------------------------------------------- */

static int clamp(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

/* Puts the sprite of this type in the middle, if there is one. */
static void centre_on(const LiveShown *now, int type, int *sx, int *sy)
{
    int i;

    for (i = 0; i < now->nsprites; i++)
        if (now->sprites[i].type == type) {
            *sx = now->sprites[i].x + 24 - MV_SCREEN_W / 2;
            *sy = now->sprites[i].y + 24 - MV_SCREEN_H / 2;
            return;
        }
}

static void display(void)
{
    static char rows[MENU_ROWS][64];
    static LiveShown now;            /* the last whole copy */
    Item vbl, timer;
    unsigned long t, worst = 0, shown_worst = 0, since, woke;
    unsigned long sum = 0, most = 0;
    int pictures = 0, late = 0, moving = 0;
    int cur = 0, place = 0, show = 1, count = ST_EVERY, blanks = 0;
    int sx, sy, next = 0, type = 0, after = 0;
    u32 old = 0;

    if (checking) {
        place = check.place;
        show = 0;
    }
    sx = checking ? check.sx : live_places[place].sx;
    sy = checking ? check.sy : live_places[place].sy;
    /* A task can draw only on screens it made itself. */
    if (CreateBasicDisplay(&sc, DI_TYPE_DEFAULT, 2) < 0) {
        kprintf("play: no display\n");
        return;
    }
    vbl = GetVBLIOReq();
    timer = GetTimerIOReq();
    if (vbl < 0 || timer < 0 || InitControlPad(1) < 0 || st_init() < 0) {
        kprintf("play: display start failed\n");
        return;
    }
    SendSignal(main_task, ready);
    since = woke = now_us(timer);
    for (;;) {
        Item bm = sc.sc_BitmapItems[cur];
        u32 buttons = 0, pressed;
        int ox = sx, oy = sy, step, wait, vx, vy;

        if (DoControlPad(1, &buttons, ControlUp | ControlDown | ControlLeft |
                         ControlRight | ControlA | ControlB) < 0 || checking)
            buttons = 0;
        pressed = buttons & ~old;
        old = buttons;
        if (!writing)
            now = shown;
        if ((pressed & ControlStart) && !loading && broken == NULL) {
            menu_open = !menu_open;
            show = 1;
        } else if (menu_open) {
            if (menu_keys(pressed, now.stopped)) {
                place = menu.place;
                sx = live_places[place].sx;
                sy = live_places[place].sy;
            }
        } else {
            /* 4 pixels a blank, M1's speed, or 16 with A. */
            step = ((buttons & ControlA) ? 16 : 4) * rates[menu.rate].moving;
            if (buttons & ControlLeft)
                sx -= step;
            if (buttons & ControlRight)
                sx += step;
            if (buttons & ControlUp)
                sy -= step;
            if (buttons & ControlDown)
                sy += step;
            if (pressed & ControlX)
                show = !show;
            if ((pressed & ControlB) && now.nsprites > 0) {
                next = (next + 1) % now.nsprites;
                type = now.sprites[next].type;
            }
            if (buttons & ControlB)
                centre_on(&now, type, &sx, &sy);
        }
        sx = clamp(sx, MV_MIN_SX, MV_MAX_SX);
        sy = clamp(sy, MV_MIN_SY, MV_MAX_SY);

        t = now_us(timer);
        vx = clamp(sx - now.shake_x, MV_MIN_SX, MV_MAX_SX);
        vy = clamp(sy - now.shake_y, MV_MIN_SY, MV_MAX_SY);
        mv_animate(&anim, checking ? check.tick : blanks / ANIM_BLANKS);
        mv_blink(now.bolts);
        mv_follow(sv_cels(now.sprites, now.nsprites, vx, vy));
        mv_draw(bm, live_map(), vx, vy);
        if (!menu_open) {
            unsigned long d = now_us(timer) - t;

            sum += d;
            if (d > most)
                most = d;
        }
        if (show) {
            if (menu_open)
                menu_rows(rows, now.stopped);
            else if (++count >= ST_EVERY) {
                status_rows(rows, place, &now, shown_worst, menu.rate);
                count = 0;
            }
            /* The city holds while the menu shows, so that can take long. */
            st_redraw(rows, menu_open ? MENU_ROWS : ROWS,
                      menu_open ? MENU_ROWS : 1);
            DrawCels(bm, &st_cel);
        }
        DisplayScreen(sc.sc_Screens[cur], 0);
        cur = !cur;
        t = now_us(timer) - t;
        if (menu_open)
            count = ST_EVERY;
        else if (t > worst)
            worst = t;
        if (now_us(timer) - since >= 1000000UL) {
            shown_worst = worst;
            worst = 0;
            since = now_us(timer);
        }
        /* A test takes its picture once two whole ones show the last frame. */
        if (!menu_open && ++pictures == 500) {
            kprintf("play: 500 maps in us: average %lu, worst %lu, late %d\n",
                    sum / 500UL, most, late);
            sum = most = 0;
            pictures = late = 0;
        }
        if (held && ++after == 4)
            kprintf("play: held\n");
        if (moving && sx == ox && sy == oy)
            kprintf("play: view %d %d\n", sx, sy);
        moving = sx != ox || sy != oy;
        wait = moving ? rates[menu.rate].moving : rates[menu.rate].still;
        if (!now.stopped && !menu_open)
            blanks = (blanks + wait) % (ANIM_BLANKS * ANIM_FRAMES);
        /* The wait counts from the blank this picture began at, so that one
         * which took longer than a blank doesn't put off the next. */
        t = (now_us(timer) - woke) / 16667UL;
        if (t >= (unsigned long)wait) {
            late++;
            t = (unsigned long)wait - 1;
        }
        WaitVBL(vbl, wait - (int)t);
        woke = now_us(timer);
    }
}

/* ---- the city's task ------------------------------------------------------ */

static Item city_vbl, city_timer;

static void idle(void)
{
    for (;;)
        WaitVBL(city_vbl, 60);
}

/* platform/game's: the screen says why the city stopped. */
void GameFatal(const char *msg)
{
    kprintf("play: fatal: %s\n", msg);
    broken = msg;
    idle();
}

static void publish(void)
{
    writing = 1;
    live_show(&shown);
    writing = 0;
}

/* us since the last call. */
static long elapsed(void)
{
    static unsigned long last;
    unsigned long now = now_us(city_timer);
    long us = (long)(now - last);

    last = now;
    return us;
}

static void must_have(int place)
{
    static char path[LIVE_PATH];

    live_file(place, path);
    if (host_file_size(path) != CITY_BYTES)
        GameFatal(path);
}

/* What waits, oldest first. Returns 1 if anything did. */
static int requests(void)
{
    int any = 0;

    while (taken != asked) {
        int kind = queue[taken].kind, arg = queue[taken].arg;

        if (kind == LIVE_PLACE)
            must_have(arg);
        live_request(kind, arg);
        kprintf("play: request %d %d\n", kind, arg);
        taken = (taken + 1) % QUEUE;
        any = 1;
    }
    if (any) {
        publish();
        loading = 0;
    }
    return any;
}

/* The status line's figures, over 64 frames. work is the time a frame took,
 * the pictures drawn during it included, and waited the time after it that
 * the city waited for the clock. virtual_us of 0 starts again. */
static void measure(unsigned long work, unsigned long waited, long virtual_us)
{
    static unsigned long sum, worst, real;
    static long span;
    static int n;

    if (virtual_us != 0) {
        sum += work;
        real += work + waited;
        span += virtual_us;
        if (work > worst)
            worst = work;
        if (++n < 64)
            return;
        frame_us = sum / 64UL;
        frame_worst = worst;
        frames_a_second = (int)(64000000UL / real);
        kprintf("play: frames in us: %lu, of the clock: %ld, average %lu\n",
                real, span, frame_us);
    }
    sum = worst = real = 0;
    span = 0;
    n = 0;
}

static void read_check(void)
{
    s32 size = 0;
    char *text = (char *)LoadFile("check.txt", &size, MEMTYPE_ANY);
    unsigned long v[8];
    int i = 0, digit = 0;
    s32 at;

    if (text == NULL)
        return;
    memset(v, 0, sizeof v);
    for (at = 0; at < size && i < 8; at++) {
        if (text[at] >= '0' && text[at] <= '9') {
            v[i] = v[i] * 10UL + (unsigned long)(text[at] - '0');
            digit = 1;
        } else if (digit) {
            i++;
            digit = 0;
        }
    }
    UnloadFile(text);
    checking = 1;
    check.place = (int)v[0];
    check.seed = v[1];
    check.frame = (int)v[2];
    check.sx = (int)v[3] - 16;       /* so that no number is negative */
    check.sy = (int)v[4] - 16;
    check.tick = (int)v[5];
    check.disaster = (int)v[6] - 1;
    check.at = (int)v[7];
}

int main(int argc, char **argv)
{
    static Pace pace;
    const char *what;
    Item thread;
    int done = 0;

    (void)argc;
    (void)argv;
    city_timer = GetTimerIOReq();
    city_vbl = GetVBLIOReq();
    if (mv_init(&what) < 0 || sv_init(&what) < 0) {
        kprintf("play: can't load %s\n", what);
        return 1;
    }
    anim_init();
    read_check();
    loading = 1;
    main_task = KernelBase->kb_CurrentTask->t.n_Item;
    ready = AllocSignal(0);
    thread = CreateThread("display", 150, display, 8192);
    if (thread < 0) {
        kprintf("play: no display task, error %x\n", (int)thread);
        return 1;
    }
    WaitSignal(ready);
    host_seed = checking ? check.seed : now_us(city_timer);
    must_have(checking ? check.place : 0);
    editor_w = MV_SCREEN_W;
    editor_h = MV_SCREEN_H;
    live_start(checking ? check.place : 0);
    publish();
    loading = 0;
    elapsed();
    for (;;) {
        long length, work, waited, us;
        int wait;

        if (checking) {
            if (done == check.at && check.disaster >= 0) {
                live_request(LIVE_DISASTER, check.disaster);
                publish();
            }
            if (done == check.frame) {
                kprintf("play: state %lx calls %lx frame %d\n", state_hash(),
                        CallHash, done);
                kprintf("play: shake %d %d\n", shown.shake_x, shown.shake_y);
                held = 1;
                idle();
            }
        } else if (requests())
            elapsed();               /* loading a city isn't lateness */
        /* Holding (docs/STUB_SPEC.md, section 2). */
        if (menu_open || live_stopped()) {
            WaitVBL(city_vbl, 1);
            elapsed();
            measure(0, 0, 0);
            continue;
        }
        length = live_frame();
        if (length < 0)
            GameFatal("no frame is due");
        done++;
        publish();
        pace_ran(&pace, length);
        /* The clock is read once a frame: a reading takes a while. */
        work = elapsed();
        waited = 0;
        for (wait = pace_wait(&pace, work); wait && !checking;
             wait = pace_wait(&pace, us)) {
            WaitVBL(city_vbl, 1);
            us = elapsed();
            waited += us;
        }
        measure((unsigned long)work, (unsigned long)waited, length);
    }
}
