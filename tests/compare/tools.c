/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The tools that place things (w_tool.c): parks, networks, the 3x3, 4x4
 * and 6x6 zones and buildings with their borders, the query tool and the
 * zone status, and the tool state. */
#include <stdio.h>
#include "compare.h"
#include "state.h"

#define LOMASK 1023

extern long ref_TotalFunds;
extern short ref_autoBulldoze, ref_UserSoundOn, ref_MustUpdateFunds;
extern int ref_SoundInitialized, ref_DoAnimation;
extern int ref_Players, ref_Expensive, ref_OverRide;
extern char *ref_ResourceDir;
extern char **ref_GetResource(char *, long);
extern char *StringData(long, long *);
extern void cmp_strings_forget(void);
extern const void *cmp_view;
extern const char *cmp_view_name;

/* The port's SimView (core/sim.h), and the original's: 360 bytes, with
 * tool_state at 94, super_user at 98 and tkwin at 216, whose Tk_FakeWin
 * has its pathName at 32. */
struct port_view {
    void *next, *follow;
    short tool_state, super_user;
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
    { 0, 0 }
};
