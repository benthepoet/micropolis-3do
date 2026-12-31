/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The game on the 3DO (README.md): a living city, with its animated tiles
 * its moving sprites, the tools and the HUD, and the screens before it
 * (begin.c). The other screens and sound come later.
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
#include "../video/zoomview.h"
#include "../video/citymap.h"
#include "../video/overlay.h"
#include "../video/spriteview.h"
#include "../video/chalkview.h"
#include "../video/cursorview.h"
#include "../video/bars.h"
#include "../video/text.h"
#include "../video/hud.h"
#include "../video/toolview.h"
#include "../video/startview.h"
#include "../input/cursor.h"
#include "../video/anim.h"
#include "../game/game.h"
#include "begin.h"
#include "host.h"
#include "live.h"
#include "pace.h"
#include "replay.h"

/* platform/runner/statehash.h, whose <stdio.h> isn't the 3DO's. */
extern unsigned long state_hash(void);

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
#define SPRITE_TYPES 8                /* the original's, from 1 */
#define ANIM_BLANKS 6                /* an animated tile's frame: 10 a second */

/* A test's disc has check.txt (playcheck.py): one line of numbers, in this
 * order. The city runs to a frame and stops there. The screen shows the map
 * from sx, sy, with the animation held at tick, and over it nothing, the
 * figures (over 1) or the menu (2), the city map instead (3), the HUD (5), or
 * the tools (6), with map as the tool that is chosen. zoom 1 shows the zoomed-out view,
 * whose pixels sx and sy then are. zoom 2 ends the same, but until then each
 * picture is of another part of the map, every third the normal view, and
 * the animation and the overlays run too. map is the overlay (overlay.h), or
 * OV_COUNT for each of them in turn, TOUR blanks each, from "held" on, and
 * then the first again.
 *
 * Over 4 is a player's test: the buttons work and the cursor shows, but the
 * seed and the options are a script's. Each request for a tool is logged with
 * its frame. sx, sy and zoom mean nothing then.
 *
 * replay.txt, if it is there, has button presses that the city's task makes
 * itself (replay.h). */
#define PLAYER 4
#define WITH_HUD 5
#define WITH_TOOLS 6
#define TOUR 120
#define MOST_EVENTS 8
static struct {
    int place;
    unsigned long seed;
    int frame;
    int sx, sy, tick, over, zoom, map, pick;
    struct { int at, kind, arg; } events[MOST_EVENTS];  /* requests */
    int nevents;
} check;
static int checking, playing;        /* playing: a player's test */
static int replaying;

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
static volatile int here;            /* the place that is running */
static volatile int games;           /* how many started */
static const char *volatile broken;

/* The display's task adds requests at asked, and the city's takes them at
 * taken. */
#define QUEUE 64
static struct { int kind, arg; } queue[QUEUE];
static volatile int asked, taken;
static volatile int menu_open;       /* the city holds */
static volatile int tools_open;      /* and for this */
static volatile int holding;         /* and is between two frames */
static volatile long frames_run;

/* Returns 0 if too many wait already. */
static int ask(int kind, int arg)
{
    int next = (asked + 1) % QUEUE;

    if (next == taken)
        return 0;
    queue[asked].kind = kind;
    queue[asked].arg = arg;
    asked = next;
    return 1;
}

static unsigned long now_us(Item timer)
{
    u32 s = 0, us = 0;

    GetUSecTime(timer, &s, &us);
    return (unsigned long)s * 1000000UL + (unsigned long)us;
}

/* The number of blanks there have been. vbl is the request WaitVBL takes. */
static unsigned long blanks_now(Item vbl)
{
    u32 high = 0, low = 0;

    GetVBLTime(vbl, &high, &low);
    return (unsigned long)low;
}

/* ---- the text ----------------------------------------------------------- */

#define SAFE_X 16
#define SAFE_Y 16
#define ROW_H 10
#define ROWS 3                       /* of the figures */
#define MENU_ROWS 10
#define UNDER_HUD 40                 /* where they go then */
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

/* The original's names and prices (micropolis.tcl, ToolInfo), but for the
 * park's: it says $20, and takes $10 (BUG-003; the owner chose to show that). */
static const struct { const char *name, *price; } tools[CU_TOOLS] = {
    { "Residential Zone", "$100" }, { "Commercial Zone", "$100" },
    { "Industrial Zone", "$100" }, { "Fire Station", "$500" },
    { "Query", "free" }, { "Police Station", "$500" }, { "Wire", "$5" },
    { "Bulldozer", "$1" }, { "Rail", "$20" }, { "Road", "$10" },
    { "Chalk", "free" }, { "Eraser", "free" }, { "Stadium", "$5,000" },
    { "Park", "$10" }, { "Seaport", "$3,000" }, { "Coal Power Plant", "$3,000" },
    { "Nuclear Power Plant", "$5,000" }, { "Airport", "$10,000" }
};
static Cursor cursor;                /* the display's */

/* What the times are, for the FZ-1's checks (docs/DRAWING.md, section 1). */
static void figure_rows(char rows[MENU_ROWS][64], const LiveShown *now,
                        unsigned long draw_us, int rate)
{
    if (now->people < 0)
        strcpy(rows[0], "People not counted");
    else
        sprintf(rows[0], "People %ld", now->people);
    sprintf(rows[1], "Frame %lu ms, worst %lu, %d a second",
            frame_us / 1000UL, frame_worst / 1000UL, frames_a_second);
    sprintf(rows[2], "Drawing %lu.%lu ms worst, %d/%d",
            draw_us / 1000UL, draw_us % 1000UL / 100UL,
            60 / rates[rate].moving, 60 / rates[rate].still);
}

/* What the player must know now, in place of the tool, or NULL. */
static const char *alarm(const LiveShown *now)
{
    static char text[48];

    if (broken != NULL)
        sprintf(text, "Stopped: %.36s", broken);
    else if (loading)
        return "Loading";
    else if (now->lost)
        return "This scenario is lost";
    else
        return NULL;
    return text;
}

/* Which bars there are, and what is in them. show: the player wants them.
 * Without, the bottom one still comes for an alarm (docs/INTERFACE.md). */
static void hud_set(HudShown *h, int place, const LiveShown *now, int show)
{
    const char *what = alarm(now);
    int i;

    h->name = live_places[place].name;
    h->year = now->year;
    h->month = now->month;
    h->funds = now->funds;
    h->tax = now->tax;
    for (i = 0; i < 3; i++)
        h->demand[i] = now->demand[i];
    h->alarm = what != NULL;
    h->left = what != NULL ? what : tools[cursor.tool].name;
    h->middle = what == NULL && now->stopped ? "Paused" : "";
    h->right = what != NULL ? "" : tools[cursor.tool].price;
    /* Before the first city there is nothing to say about one. */
    bars_top = show && now->year != 0;
    bars_bottom = show || h->alarm;
}

/* ---- the menu ------------------------------------------------------------ */

/* It stands in for the game's own menu, and goes when that is built. */
#define M_PLACE 0
#define M_SPEED 1
#define M_DISASTER 2
#define M_FOLLOW 3
#define M_RATE 4
#define M_FIGURES 5
#define M_PAUSE 6
#define M_OVERLAY 7
#define M_MAP 8
#define M_ENTRIES 9

static struct {
    int entry, speed, disaster, follow, rate, figures;
} menu = { 0, 2, 0, 0, 0, 0 };

/* The overlay on the views, and what the city map shows. The titles are the
 * original's, spelling and all (micropolis.tcl, MapTitles). */
static const char *const overlays[OV_COUNT] = {
    "Micropolis Overall Map", "Residential Zone Map", "Commercial Zone Map",
    "Industrial Zone Map", "Power Grid Map", "Transportation Map",
    "Population Density Map", "Rate of Growth Map", "Traffic Density Map",
    "Pollution Desity Map", "Crime Rate Map", "Land Value Map",
    "Fire Coverage Map", "Police Coverage Map"
};
static Overlay overlay;

static void choose(int kind)
{
    OvData areas;

    live_areas(&areas);
    ov_set(&overlay, kind, &areas);
    if (!checking)
        kprintf("play: overlay %d\n", kind);
}

/* The kinds of sprite, by the original's numbers (sim.h, TRA and on). */
static const char *const kinds[SPRITE_TYPES + 1] = {
    "nothing is moving", "train", "helicopter", "airplane", "ship", "monster",
    "tornado", "explosion", "bus"
};
static int following;                /* the kind the view stays with, or 0 */

static void stop_following(const char *why)
{
    if (following != 0)
        kprintf("play: follow ends: %s\n", why);
    following = 0;
}

/* The tools' screen: asked for, and once the city holds, on the screen. */
#define TOOLS_ASKED 1
#define TOOLS_SHOWN 2

/* The city map: asked for, once the city holds, and then on the screen. */
#define MAP_ASKED 1
#define MAP_SHOWN 2
static int map_open;
/* us: to make its picture, and the longest drawing of everything and of what
 * moves. The menu shows them after the first time. */
static unsigned long map_made, map_whole, map_moved;
/* The same of the lists before a game, and of a briefing. */
static unsigned long start_drawn, brief_drawn;

static void menu_rows(char rows[MENU_ROWS][64], int stopped)
{
    int i;

    strcpy(rows[M_PLACE], "  Another city");
    if (start_drawn != 0)
        sprintf(rows[M_PLACE], "  Another city: %lu.%lu ms, %lu.%lu",
                start_drawn / 1000UL, start_drawn % 1000UL / 100UL,
                brief_drawn / 1000UL, brief_drawn % 1000UL / 100UL);
    sprintf(rows[M_SPEED], "  Speed: %s", speeds[menu.speed]);
    sprintf(rows[M_DISASTER], "  Disaster: %s", live_disasters[menu.disaster]);
    sprintf(rows[M_FOLLOW], "  Follow: %s", kinds[menu.follow]);
    sprintf(rows[M_RATE], "  Pictures: %s", rates[menu.rate].name);
    sprintf(rows[M_FIGURES], "  Figures: %s", menu.figures ? "yes" : "no");
    sprintf(rows[M_PAUSE], "  Pause: %s", stopped ? "yes" : "no");
    sprintf(rows[M_OVERLAY], "  Overlay: %s", overlays[overlay.kind]);
    strcpy(rows[M_MAP], "  City map");
    if (map_made != 0)
        sprintf(rows[M_MAP], "  City map: %lu ms, %lu.%lu, then %lu.%lu",
                map_made / 1000UL, map_whole / 1000UL,
                map_whole % 1000UL / 100UL, map_moved / 1000UL,
                map_moved % 1000UL / 100UL);
    strcpy(rows[M_ENTRIES], "Left, right: change. A: do. P: back");
    for (i = 0; i < M_ENTRIES; i++)
        if (i == menu.entry)
            rows[i][0] = '*';
}

static int turn(int v, int by, int n)
{
    return (v + by + n) % n;
}

/* The kind of sprite after this one (by 1) or before it (-1) of those there
 * are, by number: the same if there is no other, and 0 if there are none.
 * by 0: this one, or the one after. */
static int next_type(const LiveShown *now, int type, int by)
{
    int n, i;

    if (type == 0)
        type = 1;
    for (n = 0; n < SPRITE_TYPES + 1; n++) {
        int t = turn(type - 1, by == 0 ? n : by * (n + 1),
                     SPRITE_TYPES * (SPRITE_TYPES + 1)) % SPRITE_TYPES + 1;

        for (i = 0; i < now->nsprites; i++)
            if (now->sprites[i].type == t)
                return t;
    }
    return 0;
}

static void menu_keys(u32 pressed, const LiveShown *now)
{
    int by = (pressed & ControlRight) ? 1 : (pressed & ControlLeft) ? -1 : 0;

    if (pressed & ControlDown)
        menu.entry = turn(menu.entry, 1, M_ENTRIES);
    if (pressed & ControlUp)
        menu.entry = turn(menu.entry, -1, M_ENTRIES);
    switch (menu.entry) {
    case M_PLACE:
        if (pressed & ControlA) {
            bg_open(BG_START, 1);
            menu_open = 0;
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
    case M_FOLLOW:
        menu.follow = next_type(now, menu.follow, by);
        if ((pressed & ControlA) && menu.follow != 0) {
            int i;
            unsigned have = 0;

            for (i = 0; i < now->nsprites; i++)
                have |= 1U << now->sprites[i].type;
            kprintf("play: kinds %u\n", have);
            following = menu.follow;
            kprintf("play: follow %d\n", following);
            menu_open = 0;
        }
        break;
    case M_RATE:
        menu.rate = turn(menu.rate, by, NRATES);
        break;
    case M_FIGURES:
        if (by != 0 || (pressed & ControlA))
            menu.figures = !menu.figures;
        break;
    case M_PAUSE:
        if (by != 0 || (pressed & ControlA))
            ask(LIVE_PAUSE, !now->stopped);
        break;
    case M_OVERLAY:
        if (by != 0)
            choose(turn(overlay.kind, by, OV_COUNT));
        break;
    case M_MAP:
        if (pressed & ControlA)
            map_open = MAP_ASKED;
        break;
    }
}

/* ---- the display's task --------------------------------------------------- */

static int clamp(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static int show_hud = 1;             /* X */
static int alarmed;                  /* the bottom bar is there without it */

/* The view: its top left corner, in the pixels of the map at its zoom. */
typedef struct View {
    int zoom;                        /* 1: zoomed out */
    int sx, sy;
    /* What the last zoom left, and the view and cursor it made of it. */
    int was_sx, was_sy, made_sx, made_sy, made_x, made_y;
} View;

/* With the HUD the view goes further, for the map to come out from behind it. */
static void view_limit(View *v)
{
    int up = show_hud ? BARS_PAST_TOP - MV_MARGIN : 0;
    int down = show_hud || alarmed ? BARS_PAST_BOTTOM - MV_MARGIN : 0;

    v->sx = clamp(v->sx, v->zoom ? ZV_MIN_SX : MV_MIN_SX,
                  v->zoom ? ZV_MAX_SX : MV_MAX_SX);
    v->sy = clamp(v->sy, (v->zoom ? ZV_MIN_SY : MV_MIN_SY) - up,
                  (v->zoom ? ZV_MAX_SY : MV_MAX_SY) + down);
}

/* The cursor's tile in the middle, as far as the map's edges let it. */
static void view_centre(View *v)
{
    int tile = v->zoom ? 8 : 16;

    v->sx = cursor.x * tile + tile / 2 - MV_SCREEN_W / 2;
    v->sy = cursor.y * tile + tile / 2 - MV_SCREEN_H / 2;
    view_limit(v);
}

/* The other zoom, around the cursor. Back to exactly the same place if
 * neither the view nor the cursor has moved since. */
static void change_zoom(View *v)
{
    int sx = v->sx, sy = v->sy;
    int back = sx == v->made_sx && sy == v->made_sy &&
               cursor.x == v->made_x && cursor.y == v->made_y;

    v->zoom = !v->zoom;
    if (back) {
        v->sx = v->was_sx;
        v->sy = v->was_sy;
    } else
        view_centre(v);
    v->was_sx = sx;
    v->was_sy = sy;
    v->made_sx = v->sx;
    v->made_sy = v->sy;
    v->made_x = cursor.x;
    v->made_y = cursor.y;
}

/* The cursor on the tile in the middle of the view. */
static void cursor_centre(const View *v)
{
    int tile = v->zoom ? 8 : 16;

    cursor.x = clamp((v->sx + MV_SCREEN_W / 2) / tile, 0, MV_WORLD_X - 1);
    cursor.y = clamp((v->sy + MV_SCREEN_H / 2) / tile, 0, MV_WORLD_Y - 1);
}

/* How far to scroll, one way, for the cursor's tile to be MARGIN pixels
 * inside the screen: at its speed for the next tile, and faster if it is
 * further ahead. */
#define MARGIN 56
static int scroll(int at, int from, int size, int tile, int blanks)
{
    int by = 0, most;

    if (at - from < MARGIN)
        by = at - from - MARGIN;
    else if (at + tile - from > size - MARGIN)
        by = at + tile - from - (size - MARGIN);
    most = by < 0 ? -by : by;
    most = tile / 4 * blanks * (most <= tile ? 1 : most <= 2 * tile ? 2 : 4);
    return clamp(by, -most, most);
}

static void view_follow(View *v, int blanks)
{
    int tile = v->zoom ? 8 : 16;

    v->sx += scroll(cursor.x * tile, v->sx, MV_SCREEN_W, tile, blanks);
    v->sy += scroll(cursor.y * tile, v->sy, MV_SCREEN_H, tile, blanks);
    view_limit(v);
}

/* To where a place starts, zoomed as it is, with the cursor in the middle. */
static void view_place(View *v, int place)
{
    int zoom = v->zoom;

    v->zoom = 0;
    v->sx = live_places[place].sx;
    v->sy = live_places[place].sy;
    cu_start(&cursor, 0, 0);
    cursor_centre(v);
    v->zoom = zoom;
    if (zoom)
        view_centre(v);
    v->made_x = -1;
}

/* A distance in the map's pixels as one in the view's, rounded down. */
static int in_view(int v, int zoom)
{
    if (!zoom)
        return v;
    return v >= 0 ? v / 2 : -((1 - v) / 2);
}

/* Puts the sprite of this type in the middle, if there is one, and returns
 * it. */
static const SvSprite *centre_on(const LiveShown *now, int type, View *v)
{
    int i;

    for (i = 0; i < now->nsprites; i++)
        if (now->sprites[i].type == type) {
            v->sx = in_view(now->sprites[i].x + 24, v->zoom) - MV_SCREEN_W / 2;
            v->sy = in_view(now->sprites[i].y + 24, v->zoom) - MV_SCREEN_H / 2;
            return &now->sprites[i];
        }
    return NULL;
}

/* The tiles that the tool would use, in the view. */
static CCB *cursor_cels(CCB *list, const View *v)
{
    int tile = v->zoom ? 8 : 16, size = live_tool_size(cursor.tool);
    int back = size > 1;

    return cv_cels(list, (cursor.x - back) * tile - v->sx,
                   (cursor.y - back) * tile - v->sy, size * tile,
                   cursor.building);
}

/* The map, with the overlay, its sprites, the cursor and the HUD. */
static void draw_view(Item bm, const View *at, const LiveShown *now, int tick,
                      const HudShown *h, int with_cursor)
{
    View v;
    CCB *more;
    Overlay *o = overlay.kind != OV_ALL ? &overlay : NULL;
    const Chalk *chalk = live_chalk();

    /* Before the first city there is no map, but the HUD can say why. */
    if (live_map() == NULL) {
        static u32 black[2];
        static CCB none;

        bars_plain(&none, black);
        bars_stretch(&none, 0, 0, MV_SCREEN_W, MV_SCREEN_H);
        none.ccb_Flags |= CCB_LAST;
        DrawCels(bm, bars_join(&none, hud_cels(NULL, h)));
        return;
    }
    /* An earthquake's steps are halved too. */
    v = *at;
    v.sx -= in_view(now->shake_x, v.zoom);
    v.sy -= in_view(now->shake_y, v.zoom);
    view_limit(&v);
    more = v.zoom ? sv_cels_small(now->sprites, now->nsprites, v.sx, v.sy) :
           sv_cels(now->sprites, now->nsprites, v.sx, v.sy);
    if (chalk != NULL)
        more = ck_cels(more, chalk, v.sx, v.sy, v.zoom ? 8 : 16);
    if (with_cursor)
        more = cursor_cels(more, &v);
    more = hud_cels(more, h);
    if (v.zoom) {
        zv_draw(bm, live_map(), &anim, tick, now->bolts, o, more, v.sx, v.sy);
        return;
    }
    mv_animate(&anim, tick);
    mv_blink(now->bolts);
    mv_overlay(o);
    mv_follow(more);
    mv_draw(bm, live_map(), v.sx, v.sy);
}

/* The city map and the box around what v shows. An eighth of the normal
 * view's pixels, or a quarter of the other's. */
static void draw_map(Item bm, const View *v, int whole)
{
    int by = v->zoom ? 4 : 8;

    /* The view can start a little before the map. */
    cm_draw(bm, whole, (v->sx + 48) / by - 48 / by,
            (v->sy + 48) / by - 48 / by,
            MV_SCREEN_W / by, MV_SCREEN_H / by);
}

/* The D-pad on the city map: the box moves 2 of its pixels, a tile, a blank. */
static void map_keys(u32 buttons, View *v)
{
    int step = (v->zoom ? 8 : 16) * rates[menu.rate].moving;

    if (buttons & ControlLeft)
        v->sx -= step;
    if (buttons & ControlRight)
        v->sx += step;
    if (buttons & ControlUp)
        v->sy -= step;
    if (buttons & ControlDown)
        v->sy += step;
    view_limit(v);
}

static unsigned cursor_keys(u32 buttons)
{
    return ((buttons & ControlLeft) ? CU_LEFT : 0) |
           ((buttons & ControlRight) ? CU_RIGHT : 0) |
           ((buttons & ControlUp) ? CU_UP : 0) |
           ((buttons & ControlDown) ? CU_DOWN : 0) |
           ((buttons & ControlA) ? CU_USE : 0) |
           ((buttons & ControlLeftShift) ? CU_PREV : 0) |
           ((buttons & ControlRightShift) ? CU_NEXT : 0);
}

/* A test's view (zoom 2, above), at its nth picture, after pictures after the
 * city stopped. The first few of those are in the right place, but first the
 * animation runs on, and then the bolts are the wrong way. Returns the tick. */
#define RUNS_ON 8
static int wander(View *v, LiveShown *now, int n, int after)
{
    v->zoom = check.zoom != 0;
    v->sx = check.sx;
    v->sy = check.sy;
    if ((check.zoom != 2 || held) && check.map < OV_COUNT &&
        overlay.kind != check.map)
        choose(check.map);
    if (check.zoom == 2 && held && after < RUNS_ON) {
        if (after < RUNS_ON / 2)
            return n;
        now->bolts = !now->bolts;
        return check.tick;
    }
    if (check.zoom == 2 && !held) {
        choose(n / 2 % OV_COUNT);
        v->zoom = n % 3 != 0;
        v->sx = n * 52 % (ZV_MAX_SX - ZV_MIN_SX + 1) + ZV_MIN_SX;
        v->sy = n * 37 % (ZV_MAX_SY - ZV_MIN_SY + 1) + ZV_MIN_SY;
        return n / 2;
    }
    return check.tick;
}

static void display(void)
{
    static char rows[MENU_ROWS][64];
    static LiveShown now;            /* the last whole copy */
    Item vbl, timer;
    unsigned long t, worst = 0, shown_worst = 0, since;
    unsigned long began;             /* the blank this picture began at */
    unsigned long sum = 0, most = 0;
    int pictures = 0, late = 0, moving = 0;
    static HudShown hud;
    int lost = 0;                    /* what the log says */
    int cur = 0, place = 0, seen = 0, count = ST_EVERY, blanks = 0;
    int since_keys = 2;              /* blanks */
    int menu_due = 0, tools_due = 0; /* P or B was pressed, but had to wait */
    int pick = 0;                    /* chosen on the tools' screen */
    int followed = 0, after = 0, said = 0, tests = 0;
    /* Of the two screens, how many the city map isn't right on, and how many
     * have nothing of it yet. back: the overlay the views had. again: its
     * picture has to be made again, for another overlay. */
    int stale = 0, whole = 0, back = 0, again = 0;
    unsigned long toured = 0;        /* us, when the tour began */
    static View view, box;           /* box: the city map's */
    u32 old = 0;

    if (checking) {
        place = check.place;
        show_hud = playing || check.over == WITH_HUD;
        menu.figures = check.over == 1;
    }
    view_place(&view, place);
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
    since = now_us(timer);
    began = blanks_now(vbl);
    for (;;) {
        Item bm = sc.sc_BitmapItems[cur];
        u32 buttons = 0, pressed;
        int ox = view.sx, oy = view.sy, step, wait;
        int tick = blanks / ANIM_BLANKS;
        const SvSprite *on = NULL;

        if (DoControlPad(1, &buttons, ControlUp | ControlDown | ControlLeft |
                         ControlRight | ControlA | ControlB) < 0 ||
            (checking && !playing) || held)
            buttons = 0;
        pressed = buttons & ~old;
        old = buttons;
        if (!writing)
            now = shown;
        /* The same place again is a new game too, with the bulldozer in hand. */
        if (now.lost != lost) {
            lost = now.lost;
            kprintf("play: %s\n", lost ? "lost" : "a new game");
        }
        if (games != seen) {
            seen = games;
            place = here;
            view_place(&view, place);
            stop_following("another city");
        }
        if (held && (check.over == 2 || check.over == 3)) {
            menu_open = 1;
            menu.follow = next_type(&now, menu.follow, 0);
        }
        /* Nothing holds a city that broke down, and its status says why. */
        if (broken != NULL && map_open != MAP_SHOWN)
            map_open = menu_open = tools_open = 0;
        if (broken != NULL && bg_screen() != BG_NONE)
            bg_open(BG_NONE, 0);
        if (held && check.over == WITH_TOOLS && !tools_open) {
            wander(&view, &now, 0, 0);
            tools_open = TOOLS_ASKED;
        }
        if (held && check.over == 3 && !map_open) {
            wander(&view, &now, 0, 0);
            box = view;
            map_open = MAP_ASKED;
        }
        /* Each overlay in turn, by the clock, for a test's pictures. */
        if (said && check.map == OV_COUNT) {
            int nth = (int)((now_us(timer) - toured) / 16667UL / TOUR);

            if (nth % OV_COUNT != overlay.kind && nth <= OV_COUNT) {
                choose(nth % OV_COUNT);
                again = map_open == MAP_SHOWN;
            }
        } else if (held && check.map == OV_COUNT && overlay.kind != OV_ALL)
            choose(OV_ALL);
        /* Once it is open, the city still holds for another. */
        if ((map_open == MAP_ASKED && holding) || again) {
            again = 0;
            t = now_us(timer);
            cm_read(live_map(), &overlay);
            if (live_chalk() != NULL)
                cm_chalk(live_chalk()->at);
            map_made = now_us(timer) - t;
            kprintf("play: city map made in %lu us, frame %ld\n", map_made,
                    frames_run);
            stale = whole = 2;
            map_open = MAP_SHOWN;
            pressed = 0;
        }
        /* What is down when the map comes back was pressed for something
         * else. */
        if (menu_open || map_open || tools_open || loading ||
            bg_screen() != BG_NONE) {
            cursor.old = cursor_keys(buttons);
            cursor.held = 0;
        }
        /* The screens before a game. The city holds behind them. */
        if (bg_screen() != BG_NONE) {
            int game = bg_buttons(pressed);

            if (game == BG_LEFT)
                kprintf("play: start screen left, frame %ld\n", frames_run);
            else if (game >= 0) {
                /* It holds, so there is room for a request. */
                loading = 1;
                ask(LIVE_PLACE, game);
            }
            if (bg_screen() == BG_NONE) {
                since = now_us(timer);
                began = blanks_now(vbl);
                continue;
            }
            t = now_us(timer);
            if (bg_draw(bm)) {
                unsigned long *longest = bg_screen() == BG_BRIEF ?
                                         &brief_drawn : &start_drawn;

                t = now_us(timer) - t;
                DisplayScreen(sc.sc_Screens[cur], 0);
                cur = !cur;
                if (t > *longest)
                    *longest = t;
                kprintf("play: screen %d drawn in %lu us\n", bg_screen(), t);
            }
            WaitVBL(vbl, rates[menu.rate].moving);
            continue;
        }
        if (map_open == MAP_SHOWN) {
            int bx = box.sx, by = box.sy;

            if (pressed & (ControlA | ControlC)) {
                /* C leaves the views' overlay as it was, too. */
                if (pressed & ControlA) {
                    if (box.sx != view.sx || box.sy != view.sy) {
                        view = box;
                        cursor_centre(&view);
                        /* As the original's PanView (micropolis.tcl). */
                        stop_following("moved by the map");
                    }
                } else if (overlay.kind != back)
                    choose(back);
                kprintf("play: city map left for %d %d", view.sx, view.sy);
                kprintf(", frame %ld\n", frames_run);
                map_open = menu_open = 0;
                since = now_us(timer);
                began = blanks_now(vbl);
                continue;
            }
            step = (pressed & ControlRightShift) ? 1 :
                   (pressed & ControlLeftShift) ? -1 : 0;
            if (step != 0) {
                choose(turn(overlay.kind, step, OV_COUNT));
                again = 1;
                continue;
            }
            map_keys(buttons, &box);
            if (box.sx != bx || box.sy != by)
                stale = 2;
            /* Both screens get everything once, and then what moves. */
            if (stale > 0) {
                unsigned long *longest = whole ? &map_whole : &map_moved;

                t = now_us(timer);
                draw_map(bm, &box, whole > 0);
                t = now_us(timer) - t;
                DisplayScreen(sc.sc_Screens[cur], 0);
                cur = !cur;
                if (t > *longest)
                    *longest = t;
                kprintf("play: city map drawn in %lu us%s\n", t,
                        whole ? ", everything" : "");
                stale--;
                if (whole > 0)
                    whole--;
            } else if (checking && !playing && !said) {
                said = 1;
                toured = now_us(timer);
                kprintf("play: held\n");
            }
            WaitVBL(vbl, rates[menu.rate].moving);
            continue;
        }
        /* The frame that was running may have lost the game. */
        if (tools_open == TOOLS_ASKED && now.lost)
            tools_open = 0;
        if (tools_open == TOOLS_ASKED && holding) {
            tools_open = TOOLS_SHOWN;
            pick = held ? check.pick : cursor.tool;
            stale = whole = 2;
            pressed = 0;
            if (!checking)
                kprintf("play: tools open, frame %ld\n", frames_run);
        }
        if (tools_open == TOOLS_SHOWN) {
            int chose = pick;

            /* The city takes requests while it holds, so there is room. */
            if ((pressed & ControlB) ||
                ((pressed & ControlA) && cu_take(&cursor, pick, ask))) {
                tools_open = 0;
                if (!checking)
                    kprintf("play: tools left, frame %ld\n", frames_run);
                since = now_us(timer);
                began = blanks_now(vbl);
                continue;
            }
            if (pressed & (ControlLeft | ControlLeftShift))
                pick = cu_next(pick, -1);
            else if (pressed & (ControlRight | ControlRightShift))
                pick = cu_next(pick, 1);
            else if (pressed & ControlUp)
                pick = tv_beside(pick, -1);
            else if (pressed & ControlDown)
                pick = tv_beside(pick, 1);
            if (pick != chose)
                stale = 2;
            if (stale > 0) {
                t = now_us(timer);
                if (whole > 0) {
                    bars_top = bars_bottom = 0;
                    draw_view(bm, &view, &now, held ? check.tick : tick, &hud,
                              0);
                }
                tv_draw(bm, whole > 0, pick, tools[pick].name,
                        tools[pick].price);
                t = now_us(timer) - t;
                DisplayScreen(sc.sc_Screens[cur], 0);
                cur = !cur;
                if (!checking)
                    kprintf("play: tools drawn in %lu us%s\n", t,
                            whole ? ", everything" : "");
                stale--;
                if (whole > 0)
                    whole--;
            } else if (checking && !playing && !said) {
                said = 1;
                kprintf("play: held\n");
            }
            WaitVBL(vbl, rates[menu.rate].moving);
            continue;
        }
        if (map_open || tools_open)
            ;                        /* the view stays until then */
        else if (loading || broken != NULL || held)
            ;                        /* the city can't be asked for anything */
        else if ((pressed & ControlStart) || menu_due) {
            /* The city must hear first that the tool's button is up. */
            menu_due = !cu_release(&cursor, ask);
            if (!menu_due) {
                menu_open = !menu_open;
                menu.follow = next_type(&now, menu.follow, 0);
            }
        } else if (!menu_open && !now.lost &&
                   ((pressed & ControlB) || tools_due)) {
            tools_due = !cu_release(&cursor, ask);
            if (!tools_due)
                tools_open = TOOLS_ASKED;
        } else if (menu_open) {
            menu_keys(pressed, &now);
            if (map_open) {
                box = view;
                back = overlay.kind;
            }
        } else {
            /* A lost game takes no tools. */
            cu_buttons(&cursor, cursor_keys(buttons) & (now.lost ?
                       CU_LEFT | CU_RIGHT | CU_UP | CU_DOWN : ~0U),
                       since_keys, ask);
            view_follow(&view, since_keys);
            if (pressed & ControlX) {
                show_hud = !show_hud;
                view_limit(&view);
            }
            /* The view stays with a sprite until it is gone, or the player
             * moves or builds. */
            if ((buttons & (ControlLeft | ControlRight | ControlUp |
                            ControlDown)) || (pressed & ControlA))
                stop_following("moved or built");
            if (following != 0) {
                on = centre_on(&now, following, &view);
                if (on == NULL)
                    stop_following("gone");
            }
            if (on != NULL) {
                view_limit(&view);
                cursor_centre(&view);
            }
            /* For the check, twice a second or so. */
            if (on != NULL && followed++ % 8 == 0) {
                /* kprintf gets more values than these wrong. */
                kprintf("play: following type %d at %d %d", on->type, on->x, on->y);
                kprintf(", view %d %d%s\n", view.sx, view.sy,
                        view.zoom ? " zoomed out" : "");
            }
            if (pressed & ControlC)
                change_zoom(&view);
        }
        if (playing)
            tick = held ? check.tick : tick;
        else if (checking)
            tick = wander(&view, &now, tests++, after);

        hud_set(&hud, place, &now, show_hud);
        alarmed = hud.alarm && (!checking || playing);
        /* The menu takes its place, and a test's picture may have none. */
        if (menu_open || (checking && !show_hud && !playing))
            bars_top = bars_bottom = 0;
        t = now_us(timer);
        draw_view(bm, &view, &now, tick, &hud, !checking || playing);
        if (!menu_open) {
            unsigned long d = now_us(timer) - t;

            sum += d;
            if (d > most)
                most = d;
        }
        if (menu.figures || menu_open) {
            if (menu_open)
                menu_rows(rows, now.stopped);
            else if (++count >= ST_EVERY && !said) {
                figure_rows(rows, &now, shown_worst, menu.rate);
                count = 0;
            }
            /* The city holds while the menu shows, so that can take long. */
            st_redraw(rows, menu_open ? MENU_ROWS : ROWS,
                      menu_open ? MENU_ROWS : 1);
            st_cel.ccb_YPos = (Coord)((bars_top ? UNDER_HUD : SAFE_Y) * 65536L);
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
        if (!menu_open && ++pictures == 500) {
            kprintf("play: 500 maps in us: average %lu, worst %lu, late %d\n",
                    sum / 500UL, most, late);
            sum = most = 0;
            pictures = late = 0;
        }
        /* A test takes its picture once the last frame, and all the text
         * about it, has been drawn on both screens. The figures are
         * read again every ST_EVERY pictures and drawn one a picture, so it
         * waits until they are all drawn. They aren't read again after that:
         * the test's picture comes a little later. */
        if (held)
            after++;
        if (after >= 2 * ST_EVERY + 4 && !said &&
            (!menu.figures || menu_open || count == ST_EVERY - 2)) {
            int i;

            said = 1;
            toured = now_us(timer);
            if (playing) {
                kprintf("play: cursor %d %d tool %d", cursor.x, cursor.y,
                        cursor.tool);
                kprintf(", view %d %d zoom %d", view.sx, view.sy, view.zoom);
                kprintf(", core's tool %d, lit %d", now.tool, cursor.building);
                kprintf(", HUD %d\n", show_hud);
            }
            for (i = 0; i < (check.over == 2 ? MENU_ROWS : ROWS); i++)
                kprintf("play: row %s\n", rows[i]);
            kprintf("play: held\n");
        }
        if (moving && view.sx == ox && view.sy == oy && cursor.held == 0 &&
            !checking) {
            kprintf("play: view %d %d%s\n", view.sx, view.sy,
                    view.zoom ? " zoomed out" : "");
            kprintf("play: cursor %d %d\n", cursor.x, cursor.y);
        }
        moving = view.sx != ox || view.sy != oy || cursor.held > 0;
        wait = moving ? rates[menu.rate].moving : rates[menu.rate].still;
        if (!now.stopped && !menu_open)
            blanks = (blanks + wait) % (ANIM_BLANKS * ANIM_FRAMES);
        /* The wait counts from the blank this picture began at, so that one
         * which took longer than a blank doesn't put off the next. It is one
         * blank at a time, because a blank can pass between counting them and
         * starting to wait. Worked out once, from the time, it was a blank too
         * long for many a picture that took about one. */
        do
            WaitVBL(vbl, 1);
        while (blanks_now(vbl) - began < (unsigned long)wait);
        t = blanks_now(vbl);
        if (t - began > (unsigned long)wait)
            late++;
        began = t;
        since_keys = wait;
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

/* The whole city is in memory before the core is asked for it
 * (docs/STUB_SPEC.md, section 5). */
static int ready_place(int place)
{
    char path[LIVE_PATH];

    if (live_places[place].file == NULL && live_places[place].scenario == 0)
        return 1;                    /* a new city */
    live_file(place, path);
    return host_ready(path, CITY_BYTES);
}

/* What waits, oldest first. Returns 1 if anything did. */
static int requests(void)
{
    int any = 0;

    while (taken != asked) {
        int kind = queue[taken].kind, arg = queue[taken].arg;

        /* Its map was on the screen, so its file is there. */
        if (kind == LIVE_PLACE && !ready_place(LIVE_PLACE_OF(arg))) {
            kprintf("play: can't read place %d\n", LIVE_PLACE_OF(arg));
            bg_used();
        } else {
            live_request(kind, arg);
            /* Not the tools in play: a drag has many, and this takes time. */
            if (kind < LIVE_TOOL)
                kprintf("play: request %d %d\n", kind, arg);
            else if (playing)
                kprintf("play: tool %d %d frame %ld\n", kind, arg, frames_run);
            if (kind == LIVE_PLACE) {
                here = LIVE_PLACE_OF(arg);
                games++;
                bg_used();
                publish();
                kprintf("play: started with %ld\n", shown.funds);
            }
        }
        taken = (taken + 1) % QUEUE;
        any = 1;
    }
    if (any) {
        publish();
        loading = 0;
    }
    return any;
}

/* The figures, over 64 frames. work is the time a frame took,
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

/* The player's first game: LIVE_PLACE's arg. Nothing else can be asked for
 * before there is one. */
static int first_game(void)
{
    int arg;

    while (taken == asked)
        if (!bg_serve())
            WaitVBL(city_vbl, 1);
    bg_serve();                      /* the picture goes */
    arg = queue[taken].arg;
    taken = (taken + 1) % QUEUE;
    kprintf("play: request %d %d\n", LIVE_PLACE, arg);
    here = LIVE_PLACE_OF(arg);
    games++;
    return LIVE_LEVEL_OF(arg);
}

static void read_check(void)
{
    s32 size = 0;
    char *text = (char *)LoadFile("check.txt", &size, MEMTYPE_ANY);
    unsigned long v[9 + 3 * MOST_EVENTS];
    const int most = (int)(sizeof v / sizeof v[0]);
    int i = 0, digit = 0;
    s32 at;

    if (text == NULL)
        return;
    memset(v, 0, sizeof v);
    for (at = 0; at < size && i < most; at++) {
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
    playing = v[6] == PLAYER;
    check.place = (int)v[0];
    check.seed = v[1];
    check.frame = (int)v[2];
    check.sx = (int)v[3] - 16;       /* so that no number is negative */
    check.sy = (int)v[4] - 48;
    check.tick = (int)v[5];
    check.over = (int)v[6];
    check.zoom = (int)v[7];
    check.map = (int)v[8];
    if (check.over == WITH_TOOLS) {
        check.pick = check.map;
        check.map = 0;
    }
    here = check.place;
    for (i = 9; i + 2 < most && v[i + 1] != 0; i += 3) {
        check.events[check.nevents].at = (int)v[i];
        check.events[check.nevents].kind = (int)v[i + 1];
        check.events[check.nevents++].arg = (int)v[i + 2];
    }
}

static void read_replay(void)
{
    s32 size = 0;
    char *text = (char *)LoadFile("replay.txt", &size, MEMTYPE_ANY);

    if (text == NULL)
        return;
    replaying = 1;
    replay_read(text, (long)size);
}

int main(int argc, char **argv)
{
    static Pace pace;
    const char *what;
    Chalk *lines;
    Item thread;
    int done = 0, level;

    (void)argc;
    (void)argv;
    city_timer = GetTimerIOReq();
    city_vbl = GetVBLIOReq();
    anim_init();
    if (mv_init(&what) < 0 || sv_init(&what) < 0 || zv_init(&anim, &what) < 0 ||
        sv_init_small(&what) < 0 || cm_init(&what) < 0 ||
        text_init(&what) < 0 || tv_init(&what) < 0 || sp_init(&what) < 0) {
        kprintf("play: can't load %s\n", what);
        return 1;
    }
    cv_init();
    hud_init();
    lines = (Chalk *)AllocMem((s32)(2 * sizeof(Chalk)), MEMTYPE_VRAM);
    if (lines == NULL || ck_init() < 0) {
        kprintf("play: no memory for the chalk\n");
        return 1;
    }
    live_chalk_room(lines);
    read_check();
    read_replay();
    if (checking)
        loading = 1;
    else
        bg_open(BG_TITLE, 0);
    main_task = KernelBase->kb_CurrentTask->t.n_Item;
    ready = AllocSignal(0);
    thread = CreateThread("display", 150, display, 8192);
    if (thread < 0) {
        kprintf("play: no display task, error %x\n", (int)thread);
        return 1;
    }
    WaitSignal(ready);
    level = checking ? (replaying ? replay_level : 0) : first_game();
    host_seed = checking ? check.seed : now_us(city_timer);
    if (!ready_place(here))
        GameFatal("can't read the city");
    editor_w = MV_SCREEN_W;
    editor_h = MV_SCREEN_H;
    live_start(here, level);
    bg_used();
    if (checking)
        live_header(replaying ? replay_priority : 2,
                    replaying ? replay_speed : 3,
                    replaying ? replay_options : NULL);
    publish();
    kprintf("play: started with %ld\n", shown.funds);
    loading = 0;
    elapsed();
    for (;;) {
        long length, work, waited, us;
        int wait;

        if (checking) {
            int i;

            for (i = 0; i < check.nevents; i++)
                if (check.events[i].at == done)
                    live_request(check.events[i].kind, check.events[i].arg);
            if (replaying)
                replay_frame(done);
            /* A script's last frame is before what is asked for after it. */
            if (playing && done < check.frame) {
                bg_serve();
                requests();
            }
            publish();
            if (done == check.frame) {
                kprintf("play: state %lx calls %lx frame %d\n", state_hash(),
                        CallHash, done);
                kprintf("play: shake %d %d\n", shown.shake_x, shown.shake_y);
                held = holding = 1;
                idle();
            }
        } else {
            int any = requests();

            any |= bg_serve();
            if (any)
                elapsed();           /* loading a city isn't lateness */
        }
        /* Holding (docs/STUB_SPEC.md, section 2). */
        if (menu_open || tools_open || bg_screen() != BG_NONE ||
            live_stopped()) {
            holding = 1;
            WaitVBL(city_vbl, 1);
            holding = 0;
            elapsed();
            measure(0, 0, 0);
            continue;
        }
        length = live_frame();
        if (length < 0)
            GameFatal("no frame is due");
        done++;
        frames_run = done;
        publish();
        pace_ran(&pace, length);
        /* The clock is read once a frame: a reading takes a while. */
        work = elapsed();
        waited = 0;
        for (wait = pace_wait(&pace, work); wait && (!checking || playing);
             wait = pace_wait(&pace, us)) {
            WaitVBL(city_vbl, 1);
            us = elapsed();
            waited += us;
            /* This is between two frames too, and long at the slow speeds. A
             * test's last frame is before anything that follows it. */
            if (!(playing && done >= check.frame)) {
                int any = requests();

                any |= bg_serve();
                if (any)
                    elapsed();
            }
        }
        measure((unsigned long)work, (unsigned long)waited, length);
    }
}
