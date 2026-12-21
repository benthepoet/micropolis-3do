/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The tools that place things (w_tool.c): parks, networks, the 3x3, 4x4
 * and 6x6 zones and buildings with their borders, the query tool and the
 * zone status, and the tool state. */
#include <stdio.h>
#include <string.h>
#include "compare.h"
#include "state.h"

#define LOMASK 1023
/* As in sim.h. */
#define dozeState 7
#define chalkState 10
#define eraserState 11

extern long ref_TotalFunds;
extern short ref_autoBulldoze, ref_UserSoundOn, ref_MustUpdateFunds;
extern int ref_SoundInitialized, ref_DoAnimation;
extern int ref_Players, ref_Expensive, ref_OverRide;
extern char *ref_ResourceDir;
extern char **ref_GetResource(char *, long);
extern char *StringData(long, long *);
extern void cmp_strings_forget(void);
extern const void *cmp_view, *cmp_view2;
extern const char *cmp_view_name, *cmp_view2_name;
extern void *ref_OldInk;
extern void cmp_ink_forget(void);
extern int ref_sim_skip, sim_skip;

/* The port's SimView (core/sim.h), and the original's: 360 bytes, with
 * tool_state at 94, super_user at 98 and tkwin at 216, whose Tk_FakeWin
 * has its pathName at 32. */
struct port_view {
    void *next, *follow;
    short tool_state, super_user;
    int invalid, skip;
    short tool_x, tool_y;
    int w_width, w_height, pan_x, pan_y, last_x, last_y;
    char *track_info;
    int overlay_mode;
};
static struct port_view pview;
static union {
    void *p[360 / 4];
    short s[360 / 2];
} rview;
static void *rwin[196 / 4];
static char path[] = ".editor0.view";

/* The view, or none: the same on both sides, with the given tool and
 * player. */
static void
views(int none, short tool_state, short super_user, void **ref, void **port)
{
    pview.tool_state = tool_state;
    pview.super_user = super_user;
    rview.s[94 / 2] = tool_state;
    rview.s[98 / 2] = super_user;
    rwin[32 / 4] = path;
    rview.p[216 / 4] = rwin;
    cmp_view = &pview;
    cmp_view_name = path;
    *ref = none ? 0 : (void *)&rview;
    *port = none ? 0 : (void *)&pview;
}

#define TOOL(name) \
    extern int ref_##name(void *, short, short); \
    extern int name(void *, short, short);
TOOL(query_tool) TOOL(road_tool) TOOL(rail_tool) TOOL(wire_tool)
TOOL(park_tool) TOOL(residential_tool) TOOL(commercial_tool)
TOOL(industrial_tool) TOOL(police_dept_tool) TOOL(fire_dept_tool)
TOOL(stadium_tool) TOOL(coal_power_plant_tool)
TOOL(nuclear_power_plant_tool) TOOL(seaport_tool) TOOL(airport_tool)
TOOL(network_tool) TOOL(putDownPark) TOOL(putDownNetwork)
extern int ref_check3x3(void *, short, short, short, short);
extern int check3x3(void *, short, short, short, short);
extern int ref_check4x4(void *, short, short, short, short, short);
extern short check4x4(void *, short, short, short, short, short);
extern int ref_check6x6(void *, short, short, short, short);
extern short check6x6(void *, short, short, short, short);
#define BORDER(name) \
    extern int ref_##name(short, short); extern void name(short, short);
BORDER(check3x3border) BORDER(check4x4border) BORDER(check6x6border)
BORDER(doZoneStatus)
extern int ref_DoShowZoneStatus(char *, char *, char *, char *, char *,
                                char *, int, int);
extern void DoShowZoneStatus(char *, char *, char *, char *, char *, char *,
                             int, int);
extern int ref_getDensityStr(short, short, short);
extern int getDensityStr(short, short, short);
extern int ref_setWandState(void *, short), ref_DoSetWandState(void *, short);
extern void setWandState(void *, short), DoSetWandState(void *, short);

/* Tiles the tools meet: clear, rubble and other tiles autoDoze may clear,
 * and ones it may not. Below 956: the query tool's text for 956 and up is
 * past the end of res/stri.219 (BUG-019), and no city has those tiles. */
static const short tiles[] = {
    0, 0, 0, 0, 1, 2, 20, 21, 43, 44, 47, 48, 52, 56, 63, 64, 66, 76, 79,
    80, 143, 144, 207, 208, 210, 212, 220, 237, 238, 240, 244, 422, 423,
    611, 612, 692, 693, 708, 709, 745, 760, 761, 770, 779, 811, 826, 827,
    832, 840, 844, 860, 916, 924, 931, 932, 947, 948, 951, 952, 955
};
#define TILES ((int)(sizeof tiles / sizeof tiles[0]))

static short
any_tile(void)
{
    static const int bits[] = { 0, 0x1000, 0x2000, 0x4000, 0x7000, 0x3000 };

    return (short)(tiles[state_random(0, TILES - 1)] |
                   bits[state_random(0, 5)] |
                   (state_random(0, 3) ? 0 : 0x8000));
}

static long
funds(void)
{
    static const long edges[] = {
        -1, 0, 1, 4, 5, 9, 10, 11, 99, 100, 101, 499, 500, 501, 2999,
        3000, 3009, 5000, 10000, 10036, 100000
    };

    return edges[state_random(0, 20)];
}

/* A place, often near an edge or just off the map, with the square of
 * size n from (x - 1, y - 1) sometimes cleared or filled with tiles. */
static void
place(int n, int *x, int *y)
{
    int dx, dy, how;

    *x = state_random(0, 2) ? state_random(0, WORLD_X - 1) :
        state_random(-1, 2) + state_random(0, 1) * (WORLD_X - n);
    *y = state_random(0, 2) ? state_random(0, WORLD_Y - 1) :
        state_random(-1, 2) + state_random(0, 1) * (WORLD_Y - n);
    how = state_random(0, 3);
    for (dx = -1; dx < n - 1; dx++)
        for (dy = -1; dy < n - 1; dy++)
            if (how && *x + dx >= 0 && *x + dx < WORLD_X &&
                *y + dy >= 0 && *y + dy < WORLD_Y)
                ref_Map[*x + dx][*y + dy] =
                    (short)(how == 1 ? 0 : how == 2 &&
                            state_random(0, 5) ? 44 + state_random(0, 3) :
                            any_tile());
}

/* Half the time, the n by n square from (x - 1, y - 1) cleared, so that
 * the zone can go there. */
static void
clear(int n, int x, int y)
{
    int dx, dy;

    if (state_random(0, 1))
        for (dx = -1; dx < n - 1; dx++)
            for (dy = -1; dy < n - 1; dy++)
                if (x + dx >= 0 && x + dx < WORLD_X &&
                    y + dy >= 0 && y + dy < WORLD_Y)
                    ref_Map[x + dx][y + dy] = 0;
}

static void
other_state(void)
{
    static const int expensive[] = {
        0, 1, 99, 100, 101, 500, 501, 3000, 3009, 10036, 100000
    };

    /* Often a rich city, so that zones get built, and the refusal for
     * another player (-3) can come. */
    ref_TotalFunds = state_random(0, 1) ? 100000 : funds();
    ref_autoBulldoze = (short)state_random(0, 1);
    ref_UserSoundOn = (short)state_random(0, 1);
    ref_SoundInitialized = state_random(0, 1);
    ref_MustUpdateFunds = (short)state_random(0, 1);
    ref_DoAnimation = state_random(0, 1);
    ref_Players = state_random(0, 1) ? 1 : state_random(0, 3);
    ref_OverRide = state_random(0, 3) ? 0 : 1;
    ref_Expensive = expensive[state_random(0, 10)];
    ref_rand__next = cmp_random();
}

#define EACH(tries) \
    int k, i, x, y; \
    state_start(); \
    for (k = 0; k < STATES; k++) \
        for (state_set(k), i = 0; i < (tries); i++)

static const short bases[] = {
    240, 423, 612, 693, 709, 745, 761, 770, 779, 811, 0, 1, 955
};

static void
run_check3x3(void)
{
    EACH(12) {
        void *rv, *pv;
        short base = bases[state_random(0, 12)];
        short tool = (short)state_random(0, 19);
        int a, b;

        place(3, &x, &y);
        clear(3, x, y);
        other_state();
        views(state_random(0, 3) == 0, tool, (short)state_random(0, 1),
              &rv, &pv);
        cmp_sync();
        a = ref_check3x3(rv, (short)x, (short)y, base, tool);
        b = check3x3(pv, (short)x, (short)y, base, tool);
        cmp_result("x, y", x, y, a, b);
        cmp_check("x, y", x, y);
    }
}

static void
run_check4x4(void)
{
    EACH(12) {
        void *rv, *pv;
        short base = bases[state_random(0, 12)];
        short tool = (short)state_random(0, 19);
        short ani = (short)state_random(0, 1);
        int a, b;

        place(4, &x, &y);
        clear(4, x, y);
        other_state();
        views(state_random(0, 3) == 0, tool, (short)state_random(0, 1),
              &rv, &pv);
        cmp_sync();
        a = (short)ref_check4x4(rv, (short)x, (short)y, base, ani, tool);
        b = check4x4(pv, (short)x, (short)y, base, ani, tool);
        cmp_result("x, y", x, y, a, b);
        cmp_check("x, y", x, y);
    }
}

static void
run_check6x6(void)
{
    EACH(12) {
        void *rv, *pv;
        short base = bases[state_random(0, 12)];
        short tool = (short)state_random(0, 19);
        int a, b;

        place(6, &x, &y);
        clear(6, x, y);
        other_state();
        views(state_random(0, 3) == 0, tool, (short)state_random(0, 1),
              &rv, &pv);
        cmp_sync();
        a = (short)ref_check6x6(rv, (short)x, (short)y, base, tool);
        b = check6x6(pv, (short)x, (short)y, base, tool);
        cmp_result("x, y", x, y, a, b);
        cmp_check("x, y", x, y);
    }
}

#define RUN_BORDER(name, n) \
static void \
run_##name(void) \
{ \
    EACH(8) { \
        place(n + 2, &x, &y); \
        other_state(); \
        cmp_sync(); \
        ref_##name((short)x, (short)y); \
        name((short)x, (short)y); \
        cmp_check("x, y", x, y); \
    } \
}
RUN_BORDER(check3x3border, 3)
RUN_BORDER(check4x4border, 4)
RUN_BORDER(check6x6border, 6)

/* A tool, or putDownPark and putDownNetwork, at a place. Those two don't
 * check the place, as their callers do, so theirs is on the map. Without a
 * view, putDownNetwork reads view->tool_state from nowhere in the
 * original too, so the network gets one always (none is 0). */
#define RUN_TOOL(name, n, none) \
static void \
run_##name(void) \
{ \
    EACH(10) { \
        void *rv, *pv; \
        int a, b; \
\
        place(n, &x, &y); \
        if (n == 0) { \
            x = x < 0 ? 0 : x >= WORLD_X ? WORLD_X - 1 : x; \
            y = y < 0 ? 0 : y >= WORLD_Y ? WORLD_Y - 1 : y; \
            if (state_random(0, 1)) /* clear, flags or not */ \
                ref_Map[x][y] = (short)(state_random(0, 1) ? 0 : \
                                        0x1000 * state_random(1, 15)); \
        } \
        other_state(); \
        views((none) && state_random(0, 3) == 0, \
              (short)state_random(0, 19), (short)state_random(0, 1), \
              &rv, &pv); \
        cmp_sync(); \
        a = ref_##name(rv, (short)x, (short)y); \
        b = name(pv, (short)x, (short)y); \
        cmp_result("x, y", x, y, a, b); \
        cmp_check("x, y", x, y); \
    } \
    cmp_view = 0; \
}
RUN_TOOL(putDownPark, 0, 1)
RUN_TOOL(putDownNetwork, 0, 0)
RUN_TOOL(road_tool, 1, 1)
RUN_TOOL(rail_tool, 1, 1)
RUN_TOOL(wire_tool, 1, 1)
RUN_TOOL(park_tool, 1, 1)
RUN_TOOL(residential_tool, 3, 1)
RUN_TOOL(commercial_tool, 3, 1)
RUN_TOOL(industrial_tool, 3, 1)
RUN_TOOL(police_dept_tool, 3, 1)
RUN_TOOL(fire_dept_tool, 3, 1)
RUN_TOOL(stadium_tool, 4, 1)
RUN_TOOL(coal_power_plant_tool, 4, 1)
RUN_TOOL(nuclear_power_plant_tool, 4, 1)
RUN_TOOL(seaport_tool, 4, 1)
RUN_TOOL(airport_tool, 6, 1)
RUN_TOOL(network_tool, 1, 0)

/* Every category at every half-tile, in each state. */
static void
run_getDensityStr(void)
{
    EACH(1) {
        short c;

        (void)i;
        cmp_sync();
        for (c = 0; c < 5; c++)
            for (x = 0; x < WORLD_X; x += 3)
                for (y = 0; y < WORLD_Y; y += 2) {
                    cmp_result("category, place", c, x * 1000 + y,
                               ref_getDensityStr(c, (short)x, (short)y),
                               getDensityStr(c, (short)x, (short)y));
                }
        cmp_check("state", k, 0);
    }
}

static char resdir[] = CITY_DIR "/../res";

/* Both sides read the files, as the platform will have before the core
 * asks for a line (tests/harness/compare/README.md). */
static void
load_strings(void)
{
    static const int ids[4] = { 202, 219, 301, 356 };
    int f;

    cmp_strings_forget();
    ref_ResourceDir = resdir;
    cmp_sync();
    for (f = 0; f < 4; f++) {
        long size;

        ref_GetResource("stri", ids[f]);
        StringData(ids[f], &size);
    }
}

/* Every tile below 956 at some place, and the overlays there. */
static void
run_doZoneStatus(void)
{
    int t = 0, k, i, x, y;

    state_start();
    load_strings();
    for (k = 0; k < STATES; k++)
        for (state_set(k), i = 0; i < 40; i++, t = (t + 7) % 956) {
            x = state_random(0, WORLD_X - 1);
            y = state_random(0, WORLD_Y - 1);
            ref_Map[x][y] = (short)(t | (state_random(0, 1) ? 0x2400 : 0));
            cmp_sync();
            ref_doZoneStatus((short)x, (short)y);
            doZoneStatus((short)x, (short)y);
            cmp_check("x, y", x, y);
        }
}

static void
run_DoShowZoneStatus(void)
{
    static char *texts[] = { "", "Clear", "Ur 238", "Very High",
                             "Steelers 38  Bears 3", "{", "a b" };
    int i;

    state_start();
    for (i = 0; i < 49; i++) {
        cmp_sync();
        ref_DoShowZoneStatus(texts[i % 7], texts[i / 7], texts[(i + 1) % 7],
                             texts[(i + 2) % 7], texts[(i + 3) % 7],
                             texts[(i + 4) % 7], i - 3, 200 - i * 9);
        DoShowZoneStatus(texts[i % 7], texts[i / 7], texts[(i + 1) % 7],
                         texts[(i + 2) % 7], texts[(i + 3) % 7],
                         texts[(i + 4) % 7], i - 3, 200 - i * 9);
        cmp_check("try", i, 0);
    }
}

static void
run_query_tool(void)
{
    int k, i, x, y;

    state_start();
    load_strings();
    for (k = 0; k < STATES; k++)
        for (state_set(k), i = 0; i < 10; i++) {
            void *rv, *pv;
            int a, b;

            place(1, &x, &y);
            /* Below 956 (BUG-019): the random maps have every tile. */
            if (x >= 0 && x < WORLD_X && y >= 0 && y < WORLD_Y &&
                (ref_Map[x][y] & LOMASK) >= 956)
                ref_Map[x][y] = any_tile();
            views(state_random(0, 3) == 0, 4, 0, &rv, &pv);
            cmp_sync();
            a = ref_query_tool(rv, (short)x, (short)y);
            b = query_tool(pv, (short)x, (short)y);
            cmp_result("x, y", x, y, a, b);
            cmp_check("x, y", x, y);
        }
    cmp_view = 0;
}

static void
run_setWandState(void)
{
    EACH(4) {
        void *rv, *pv;
        short state = (short)state_random(-2, 21);

        (void)x;
        (void)y;
        other_state();
        views(0, (short)state_random(0, 19), 0, &rv, &pv);
        cmp_sync();
        ref_setWandState(rv, state);
        setWandState(pv, state);
        cmp_result("state", state, 0, rview.s[94 / 2], pview.tool_state);
        cmp_check("state", state, 0);
    }
    cmp_view = 0;
}

static void
run_DoSetWandState(void)
{
    int i;

    state_start();
    for (i = -2; i < 22; i++) {
        void *rv, *pv;

        views(0, 0, 0, &rv, &pv);
        cmp_sync();
        ref_DoSetWandState(rv, (short)i);
        DoSetWandState(pv, (short)i);
        cmp_check("state", i, 0);
    }
    cmp_view = 0;
}

/* Part 2: the chalk, the eraser, and a tool used by a press, a drag and a
 * release. Two editors, each side's linked into its sim only for the
 * call: they are outside the engine's memory. Offsets in the original's
 * view: invalid 48, skip 56, tool_x 86, tool_y 88, tool_x_const 90,
 * tool_y_const 92, w_width 124, w_height 128, pan_x 148, pan_y 152,
 * tile_x .. tile_height 156 .. 168, last_x 196, last_y 200, track_info
 * 208, flags 224 (1: a redraw is pending, so EventuallyRedrawView queues
 * nothing) and overlay_mode 348. Its Tk window has dispPtr at 4, whose
 * lastEventTime, at 12, ChalkStart reads. */
#define I(off) ((off) / 4)
#define S(off) ((off) / 2)

static struct port_view pv2[2];
static union {
    void *p[360 / 4];
    int i[360 / 4];
    short s[360 / 2];
} rv2[2];
static void *rwin2[2][196 / 4];
static int rdisp[64];
static char path0[] = ".editor0.view", path1[] = ".head0.editor1";

static void
two_views(void)
{
    int v;

    for (v = 0; v < 2; v++) {
        struct port_view *p = &pv2[v];
        int ww = state_random(0, 3) ? 256 : state_random(16, 2000);
        int wh = state_random(0, 3) ? 256 : state_random(16, 2000);
        int px = state_random(-100, WORLD_X * 16 + 100);
        int py = state_random(-100, WORLD_Y * 16 + 100);

        /* The line a view is drawing stays its own. */
        void *rinfo = rv2[v].p[I(208)];
        char *pinfo = p->track_info;

        memset(p, 0, sizeof *p);
        memset(&rv2[v], 0, sizeof rv2[v]);
        rv2[v].p[I(208)] = rinfo;
        p->track_info = pinfo;
        p->next = v == 0 ? (void *)&pv2[1] : 0;
        rv2[v].p[0] = v == 0 ? (void *)&rv2[1] : 0;
        p->tool_state = (short)state_random(0, 19);
        p->super_user = 0;
        p->invalid = state_random(0, 1);
        p->skip = state_random(0, 5);
        p->tool_x = (short)state_random(0, 2000);
        p->tool_y = (short)state_random(0, 1600);
        p->w_width = ww;
        p->w_height = wh;
        p->pan_x = px;
        p->pan_y = py;
        p->last_x = state_random(0, WORLD_X * 16 - 1);
        p->last_y = state_random(0, WORLD_Y * 16 - 1);
        p->overlay_mode = state_random(0, 1);
        rv2[v].s[S(94)] = p->tool_state;
        rv2[v].s[S(98)] = p->super_user;
        rv2[v].i[I(48)] = p->invalid;
        rv2[v].i[I(56)] = p->skip;
        rv2[v].s[S(86)] = p->tool_x;
        rv2[v].s[S(88)] = p->tool_y;
        rv2[v].s[S(90)] = -1;
        rv2[v].s[S(92)] = -1;
        rv2[v].i[I(124)] = ww;
        rv2[v].i[I(128)] = wh;
        rv2[v].i[I(148)] = px;
        rv2[v].i[I(152)] = py;
        rv2[v].i[I(156)] = 0;
        rv2[v].i[I(160)] = 0;
        rv2[v].i[I(164)] = WORLD_X;
        rv2[v].i[I(168)] = WORLD_Y;
        rv2[v].i[I(196)] = p->last_x;
        rv2[v].i[I(200)] = p->last_y;
        rv2[v].i[I(224)] = 1;
        rv2[v].i[I(348)] = p->overlay_mode;
        rwin2[v][32 / 4] = v == 0 ? path0 : path1;
        rwin2[v][4 / 4] = rdisp;
        rv2[v].p[216 / 4] = rwin2[v];
    }
    cmp_view = &pv2[0];
    cmp_view_name = path0;
    cmp_view2 = &pv2[1];
    cmp_view2_name = path1;
}

static void
attach(void)
{
    ref_sim->editor = (unsigned char *)&rv2[0];
    sim->editor = (unsigned char *)&pv2[0];
}

/* And the original's free list emptied (seams.c, InkStart). */
static void
detach(void)
{
    ref_sim->editor = sim->editor = 0;
    ref_OldInk = 0;
    cmp_ink_forget();
}

/* The fields part 2 writes, in both views. track_info is an address in
 * the engine's memory. */
static void
same_views(long a, long b)
{
    int v;

    for (v = 0; v < 2; v++) {
        struct port_view *p = &pv2[v];

        cmp_result("view tool_state", a, v, rv2[v].s[S(94)], p->tool_state);
        cmp_result("view invalid", a, v, rv2[v].i[I(48)], p->invalid);
        cmp_result("view skip", a, v, rv2[v].i[I(56)], p->skip);
        cmp_result("view tool_x", a, v, rv2[v].s[S(86)], p->tool_x);
        cmp_result("view tool_y", a, v, rv2[v].s[S(88)], p->tool_y);
        cmp_result("view last_x", a, v, rv2[v].i[I(196)], p->last_x);
        cmp_result("view last_y", a, v, rv2[v].i[I(200)], p->last_y);
        cmp_result("view overlay_mode", a, v, rv2[v].i[I(348)],
                   p->overlay_mode);
        cmp_pointer("view track_info", a, v, rv2[v].p[I(208)],
                    p->track_info);
    }
    (void)b;
}

static void
part2_start(int strings)
{
    sim_start();
    if (strings)
        load_strings();
    ref_OldInk = 0;
    cmp_ink_forget();
    /* No view is drawing a line from an earlier case. */
    rv2[0].p[I(208)] = rv2[1].p[I(208)] = 0;
    pv2[0].track_info = pv2[1].track_info = 0;
}

/* The query tool reads past the end of res/stri.219 for tiles of 956 and
 * up (BUG-019), which no city has: the random maps lose them. */
static void
no_high_tiles(void)
{
    int x, y;

    for (x = 0; x < WORLD_X; x++)
        for (y = 0; y < WORLD_Y; y++)
            while ((ref_Map[x][y] & LOMASK) >= 956)
                ref_Map[x][y] = any_tile();
}

/* Points on a line, often near the last, sometimes off the map. */
static void
near_point(int *x, int *y, int lx, int ly)
{
    if (state_random(0, 3)) {
        *x = lx + state_random(-40, 40);
        *y = ly + state_random(-40, 40);
    } else {
        *x = state_random(-30, WORLD_X * 16 + 30);
        *y = state_random(-30, WORLD_Y * 16 + 30);
    }
}

extern int ref_ChalkTool(void *, short, short, short, short);
extern int ChalkTool(void *, short, short, short, short);
extern int ref_EraserTool(void *, short, short, short);
extern int EraserTool(void *, short, short, short);
extern int ref_InkInBox(void *, int, int, int, int);
extern int ref_ChalkStart(void *, int, int, int), ref_ChalkTo(void *, int, int);
extern void ChalkStart(void *, int, int, int), ChalkTo(void *, int, int);
extern int ref_EraserStart(void *, int, int), ref_EraserTo(void *, int, int);
extern void EraserStart(void *, int, int), EraserTo(void *, int, int);
extern int InkInBox(void *, int, int, int, int);
extern int ref_do_tool(void *, short, short, short, short);
extern int do_tool(void *, short, short, short, short);
extern int ref_current_tool(void *, short, short, short);
extern int current_tool(void *, short, short, short);
extern int ref_DoTool(void *, short, short, short);
extern void DoTool(void *, short, short, short);
extern int ref_ToolDown(void *, int, int), ref_ToolDrag(void *, int, int);
extern int ref_ToolUp(void *, int, int);
extern void ToolDown(void *, int, int), ToolDrag(void *, int, int);
extern void ToolUp(void *, int, int);
extern int ref_MakeSoundOn(void *, char *, char *);
extern void MakeSoundOn(void *, char *, char *);
extern int ref_InvalidateEditors(void);
extern void InvalidateEditors(void);

/* Lines drawn in chalk, each of up to 30 points (the 32-point block
 * holds them without realloc), on either view; between lines, the eraser
 * takes some away, and later lines reuse the freed ones. */
/* 0: ChalkTool and EraserTool; 1: ChalkStart, ChalkTo, EraserStart and
 * EraserTo, called directly. */
static int direct;

static void
chalk(int v, int x, int y, short color, int first)
{
    if (!direct) {
        ref_ChalkTool(&rv2[v], (short)x, (short)y, color, (short)first);
        ChalkTool(&pv2[v], (short)x, (short)y, color, (short)first);
    } else if (first) {
        ref_ChalkStart(&rv2[v], x, y, color);
        ChalkStart(&pv2[v], x, y, color);
    } else {
        ref_ChalkTo(&rv2[v], x, y);
        ChalkTo(&pv2[v], x, y);
    }
}

static void
eraser(int v, int x, int y, int first, long a, long b)
{
    if (!direct) {
        cmp_result("eraser", a, b,
                   ref_EraserTool(&rv2[v], (short)x, (short)y, (short)first),
                   EraserTool(&pv2[v], (short)x, (short)y, (short)first));
    } else if (first) {
        ref_EraserStart(&rv2[v], x, y);
        EraserStart(&pv2[v], x, y);
    } else {
        ref_EraserTo(&rv2[v], x, y);
        EraserTo(&pv2[v], x, y);
    }
}

static void
run_chalk(void)
{
    int k, i;

    part2_start(0);
    for (k = 0; k < STATES; k++) {
        state_set(k);
        for (i = 0; i < 12; i++) {
            int v = state_random(0, 1), n = state_random(0, 30), j;
            int x = state_random(0, WORLD_X * 16 - 1);
            int y = state_random(0, WORLD_Y * 16 - 1);
            short color = (short)state_random(0, 15);

            other_state();
            two_views();
            cmp_sync();
            attach();
            chalk(v, x, y, color, 1);
            detach();
            same_views(k * 100 + i, 0);
            cmp_check("state, line", k, i);
            for (j = 0; j < n; j++) {
                /* A step of 0 adds no point. */
                if (state_random(0, 5)) near_point(&x, &y, x, y);
                cmp_sync();
                attach();
                chalk(v, x, y, color, 0);
                detach();
                same_views(k * 100 + i, j);
                cmp_check("line, point", k * 100 + i, j);
            }
            for (j = state_random(0, 4); j > 0; j--) {
                int first = state_random(0, 1);

                near_point(&x, &y, x, y);
                cmp_sync();
                attach();
                eraser(v, x, y, first, k * 100 + i, j);
                detach();
                same_views(k * 100 + i, j);
                cmp_check("line, eraser", k * 100 + i, j);
            }
        }
    }
    cmp_view = cmp_view2 = 0;
}

static void run_ChalkTool(void) { direct = 0; run_chalk(); }
static void run_EraserTool(void) { direct = 0; run_chalk(); }
static void run_ChalkStart(void) { direct = 1; run_chalk(); }
static void run_ChalkTo(void) { direct = 1; run_chalk(); }
static void run_EraserStart(void) { direct = 1; run_chalk(); }
static void run_EraserTo(void) { direct = 1; run_chalk(); }

/* Every line in the overlay against boxes near it and far from it. */
static void
run_InkInBox(void)
{
    int k, i, line = 0;

    part2_start(0);
    for (k = 0; k < 4; k++) {
        state_set(k);
        for (i = 0; i < 20; i++) {
            int n = state_random(0, 30), j;
            int x = state_random(0, WORLD_X * 16 - 1);
            int y = state_random(0, WORLD_Y * 16 - 1);

            two_views();
            cmp_sync();
            attach();
            ref_ChalkTool(&rv2[0], (short)x, (short)y, 0, 1);
            ChalkTool(&pv2[0], (short)x, (short)y, 0, 1);
            for (j = 0; j < n; j++) {
                near_point(&x, &y, x, y);
                ref_ChalkTool(&rv2[0], (short)x, (short)y, 0, 0);
                ChalkTool(&pv2[0], (short)x, (short)y, 0, 0);
            }
            detach();
            cmp_check("state, line", k, i);
        }
    }
    {
        void *r = ref_sim->overlay;
        void *p = sim->overlay;

        for (; r != NULL && p != NULL;
             r = *(void **)r, p = *(void **)p, line++)
            for (i = 0; i < 300; i++) {
                int x = state_random(-20, WORLD_X * 16 + 20);
                int y = state_random(-20, WORLD_Y * 16 + 20);
                int w = state_random(0, 3) ? 16 : state_random(0, 400);
                int h = state_random(0, 3) ? 16 : state_random(0, 400);

                if (state_random(0, 1)) {
                    /* Near the line's own box. */
                    int *ri = (int *)r;

                    x = ri[7] + state_random(-30, 30);
                    y = ri[8] + state_random(-30, 30);
                } else if (state_random(0, 1)) {
                    /* A box of no width or height with an edge on one of
                     * the line's points, or next to it. */
                    int *ri = (int *)r;
                    short *pts = *(short **)((char *)r + 24);
                    int n = state_random(0, ri[4] - 1), m;

                    x = ri[1];
                    y = ri[2];
                    for (m = 1; m <= n; m++) {
                        x += pts[2 * m];
                        y += pts[2 * m + 1];
                    }
                    x += state_random(-1, 1);
                    y += state_random(-1, 1);
                    w = state_random(0, 1) ? 0 : state_random(0, 3);
                    h = state_random(0, 1) ? 0 : state_random(0, 3);
                    if (state_random(0, 1))
                        x -= w;
                    if (state_random(0, 1))
                        y -= h;
                }
                cmp_result("line, box", line, i,
                           ref_InkInBox(r, x, y, x + w, y + h),
                           InkInBox(p, x, y, x + w, y + h));
            }
        cmp_result("lines", line, 0, r == NULL, p == NULL);
    }
}

/* Every state, at pixels on and off the map; the chalk starts a line
 * only when a press does, and stays under 32 points. */
static void
run_do_tool(void)
{
    int k, i, points[2] = { 0, 0 };

    part2_start(1);
    for (k = 0; k < STATES; k++)
        for (state_set(k), no_high_tiles(), i = 0; i < 60; i++) {
            int v = state_random(0, 1);
            short state = (short)state_random(-1, 20);
            short first = (short)state_random(0, 1);
            int x = state_random(-40, WORLD_X * 16 + 40);
            int y = state_random(-40, WORLD_Y * 16 + 40);
            int a, b;

            other_state();
            two_views();
            /* The chalk goes on with the view's line, under 32 points,
             * or starts one. */
            if (state == chalkState) {
                if (points[v] == 0 || points[v] >= 28)
                    first = 1;
                points[v] = first ? 1 : points[v] + 1;
            }
            cmp_sync();
            attach();
            a = ref_do_tool(&rv2[v], state, (short)x, (short)y, first);
            b = do_tool(&pv2[v], state, (short)x, (short)y, first);
            detach();
            /* The eraser may have freed a view's line. */
            if (state == eraserState)
                points[0] = points[1] = 0;
            cmp_result("state, tool", k, state, a, b);
            same_views(k, state);
            cmp_check("state, tool", k, state);
        }
    cmp_view = cmp_view2 = 0;
}

/* current_tool: the view's own tool, not the chalk or eraser (do_tool
 * has those). */
static void
run_current_tool(void)
{
    int k, i;

    part2_start(1);
    for (k = 0; k < STATES; k++)
        for (state_set(k), no_high_tiles(), i = 0; i < 30; i++) {
            int v = state_random(0, 1), a, b;
            int x = state_random(-40, WORLD_X * 16 + 40);
            int y = state_random(-40, WORLD_Y * 16 + 40);

            other_state();
            two_views();
            if (pv2[v].tool_state == chalkState ||
                pv2[v].tool_state == eraserState)
                pv2[v].tool_state = rv2[v].s[S(94)] = dozeState;
            cmp_sync();
            attach();
            a = ref_current_tool(&rv2[v], (short)x, (short)y, 1);
            b = current_tool(&pv2[v], (short)x, (short)y, 1);
            detach();
            cmp_result("state, try", k, i, a, b);
            same_views(k, i);
            cmp_check("state, try", k, i);
        }
    cmp_view = cmp_view2 = 0;
}

/* DoTool, as the editor's command calls it: a tool at a tile, on or off
 * the map, with its refusals and their sounds. Every tool but the chalk
 * (whose line it would leave open). */
static void
run_DoTool(void)
{
    int k, i;

    part2_start(1);
    for (k = 0; k < STATES; k++)
        for (state_set(k), no_high_tiles(), i = 0; i < 40; i++) {
            int v = state_random(0, 1);
            short tool = (short)state_random(-1, 20);
            int x = state_random(-3, WORLD_X + 2);
            int y = state_random(-3, WORLD_Y + 2);

            if (tool == chalkState)
                tool = eraserState;
            place(1, &x, &y);
            other_state();
            ref_sim_skip = state_random(0, 3);
            two_views();
            cmp_sync();
            attach();
            ref_DoTool(&rv2[v], tool, (short)x, (short)y);
            DoTool(&pv2[v], tool, (short)x, (short)y);
            detach();
            same_views(k * 100 + i, tool);
            cmp_check("state, try", k, i);
        }
    cmp_view = cmp_view2 = 0;
}

/* A press, drags, and a release, with each tool, as a player makes them:
 * window points, which ViewPixel turns into map pixels. Chalk lines stay
 * under 32 points. */
/* 0: drags, then a release; 1: drags only; 2: releases only. */
static int moves;

static void
run_press(void)
{
    int k, i;

    part2_start(1);
    for (k = 0; k < STATES; k++)
        for (state_set(k), no_high_tiles(), i = 0; i < 14; i++) {
            int v = state_random(0, 1), n, j, x, y;
            short tool = (short)state_random(0, 19);

            other_state();
            two_views();
            pv2[v].tool_state = rv2[v].s[S(94)] = tool;
            x = state_random(-20, pv2[v].w_width + 20);
            y = state_random(-20, pv2[v].w_height + 20);
            cmp_sync();
            attach();
            ref_ToolDown(&rv2[v], x, y);
            ToolDown(&pv2[v], x, y);
            detach();
            same_views(k * 100 + i, -1);
            cmp_check("state, press", k, i);
            n = tool == chalkState ? state_random(0, 25) :
                state_random(0, 5);
            for (j = 0; j <= n; j++) {
                if (state_random(0, 3) == 0) {
                    /* Exactly diagonal, in whole tiles: the corners are
                     * filled where dtx equals dty. */
                    int d = 16 * state_random(1, 6);

                    x += state_random(0, 1) ? d : -d;
                    y += state_random(0, 1) ? d : -d;
                } else if (state_random(0, 4)) {
                    x += state_random(-48, 48);
                    y += state_random(-48, 48);
                } else {
                    x = state_random(-20, pv2[v].w_width + 20);
                    y = state_random(-20, pv2[v].w_height + 20);
                }
                cmp_sync();
                attach();
                if (moves == 1 || (moves == 0 && j < n)) {
                    ref_ToolDrag(&rv2[v], x, y);
                    ToolDrag(&pv2[v], x, y);
                } else {
                    ref_ToolUp(&rv2[v], x, y);
                    ToolUp(&pv2[v], x, y);
                }
                detach();
                same_views(k * 100 + i, j);
                cmp_check("press, drag", k * 100 + i, j);
            }
        }
    cmp_view = cmp_view2 = 0;
}

static void run_ToolDown(void) { moves = 0; run_press(); }
static void run_ToolDrag(void) { moves = 1; run_press(); }
static void run_ToolUp(void) { moves = 2; run_press(); }

static void
run_MakeSoundOn(void)
{
    static char *ids[] = { "UhUh", "Sorry", "Chalk", "a b" };
    int i;

    part2_start(0);
    for (i = 0; i < 32; i++) {
        int v = i % 2;

        ref_UserSoundOn = (short)(i / 2 % 2);
        ref_SoundInitialized = i / 4 % 2;
        two_views();
        cmp_sync();
        ref_MakeSoundOn(&rv2[v], "edit", ids[i / 8]);
        MakeSoundOn(&pv2[v], "edit", ids[i / 8]);
        cmp_check("try", i, 0);
    }
    cmp_view = cmp_view2 = 0;
}

static void
run_InvalidateEditors(void)
{
    int i;

    part2_start(0);
    for (i = 0; i < 20; i++) {
        two_views();
        ref_sim_skip = state_random(0, 3);
        cmp_sync();
        if (i % 4) {
            attach();
            /* One editor, or two. */
            if (i % 4 == 1)
                rv2[0].p[0] = 0, pv2[0].next = 0;
        }
        ref_InvalidateEditors();
        InvalidateEditors();
        detach();
        same_views(i, 0);
        cmp_check("try", i, 0);
    }
    cmp_view = cmp_view2 = 0;
}

#define CASE(name) { #name, run_##name }

const CmpCase cases_tools[] = {
    CASE(putDownPark), CASE(putDownNetwork),
    CASE(check3x3border), CASE(check3x3), CASE(check4x4border),
    CASE(check4x4), CASE(check6x6border), CASE(check6x6),
    CASE(getDensityStr), CASE(doZoneStatus), CASE(DoShowZoneStatus), CASE(query_tool),
    CASE(setWandState), CASE(DoSetWandState),
    CASE(road_tool), CASE(rail_tool), CASE(wire_tool), CASE(park_tool),
    CASE(residential_tool), CASE(commercial_tool), CASE(industrial_tool),
    CASE(police_dept_tool), CASE(fire_dept_tool), CASE(stadium_tool),
    CASE(coal_power_plant_tool), CASE(nuclear_power_plant_tool),
    CASE(seaport_tool), CASE(airport_tool), CASE(network_tool),
    CASE(ChalkTool), CASE(ChalkStart), CASE(ChalkTo), CASE(EraserTool),
    CASE(EraserStart), CASE(EraserTo), CASE(InkInBox), CASE(ToolDrag),
    CASE(ToolUp), CASE(do_tool), CASE(current_tool),
    CASE(DoTool), CASE(ToolDown), CASE(MakeSoundOn), CASE(InvalidateEditors),
    { 0, 0 }
};
