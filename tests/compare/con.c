/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Laying and bulldozing: w_con.c, and w_tool.c's bulldozer with what it
 * calls (checkBigZone, checkSize, the rubble, DidTool). */
#include "compare.h"
#include "state.h"

#define LOMASK 1023
#define ZONEBIT 1024

extern short *Map[WORLD_X];
extern long ref_TotalFunds;
extern short ref_autoBulldoze, ref_UserSoundOn, ref_MustUpdateFunds;
extern int ref_SoundInitialized, ref_DoAnimation;

extern int ref_ConnecTile(short, short, short *, short);
extern int ConnecTile(short, short, short *, short);
#define LAY(name) \
    extern int ref_##name(int, int, short *); \
    extern int name(int, int, short *);
LAY(_LayDoze) LAY(_LayRoad) LAY(_LayRail) LAY(_LayWire)
extern int ref__FixZone(int, int, short *), ref__FixSingle(int, int, short *);
extern void _FixZone(int, int, short *), _FixSingle(int, int, short *);
extern short ref_checkBigZone(short, short *, short *);
extern short checkBigZone(short, short *, short *);
extern short ref_checkSize(short), checkSize(short);
#define RUBBLE(name) \
    extern int ref_##name(short, short); extern void name(short, short);
RUBBLE(put3x3Rubble) RUBBLE(put4x4Rubble) RUBBLE(put6x6Rubble)
extern int ref_DidTool(void *, char *, short, short);
extern void DidTool(void *, char *, short, short);
extern int ref_bulldozer_tool(void *, short, short);
extern int bulldozer_tool(void *, short, short);

/* Tiles the functions tell apart: dirt, water and its edges, rubble,
 * trees, roads and bridges, wire, rail and their crossings, the tiny
 * explosions, zone parts, and some beyond. */
static const short tiles[] = {
    0, 1, 2, 3, 4, 5, 20, 21, 43, 44, 47, 48, 52, 56, 63,
    64, 65, 66, 67, 68, 69, 73, 75, 76, 77, 78, 79, 80, 95, 143, 144, 207,
    208, 209, 210, 211, 212, 220, 221, 222, 223, 224, 225, 226, 227, 228,
    236, 237, 238, 239, 240, 244, 422, 423, 611, 612, 692, 693, 698, 708,
    709, 716, 745, 750, 751, 754, 755, 760, 761, 765, 770, 774, 778, 779,
    784, 811, 816, 826, 827, 860, 864, 867, 868, 869, 924, 925, 926, 1023
};
#define TILES ((int)(sizeof tiles / sizeof tiles[0]))

/* A tile from the list, with its high bits as play has them, or any. */
static short
any_tile(void)
{
    static const int bits[] = { 0, 0x1000, 0x2000, 0x4000, 0x7000, 0x3000 };
    int k = state_random(0, 7);

    if (k == 7)
        return (short)(cmp_random() >> 16);
    return (short)(tiles[state_random(0, TILES - 1)] |
                   bits[state_random(0, 5)] |
                   (state_random(0, 3) ? 0 : 0x8000));
}

/* Funds on and beside each cost: 1, 5, 6, 10, 20, 25, 50, 100. */
static long
funds(void)
{
    static const long edges[] = {
        0, 1, 2, 4, 5, 6, 9, 10, 11, 19, 20, 24, 25, 49, 50, 99, 100, 101,
        -1, 100000
    };

    return edges[state_random(0, 19)];
}

/* A place on the map, often on or next to an edge, with chosen tiles there
 * and around it. */
static void
place(int *x, int *y)
{
    int dx, dy;

    *x = state_random(0, 3) ? state_random(0, WORLD_X - 1) :
        state_random(0, 1) * (WORLD_X - 1);
    *y = state_random(0, 3) ? state_random(0, WORLD_Y - 1) :
        state_random(0, 1) * (WORLD_Y - 1);
    if (state_random(0, 1))
        for (dx = -1; dx <= 1; dx++)
            for (dy = -1; dy <= 1; dy++)
                if (*x + dx >= 0 && *x + dx < WORLD_X &&
                    *y + dy >= 0 && *y + dy < WORLD_Y &&
                    state_random(0, 2))
                    ref_Map[*x + dx][*y + dy] = any_tile();
}

static void
other_state(void)
{
    ref_TotalFunds = funds();
    ref_autoBulldoze = (short)state_random(0, 1);
    ref_UserSoundOn = (short)state_random(0, 1);
    ref_SoundInitialized = state_random(0, 1);
    ref_MustUpdateFunds = (short)state_random(0, 1);
    ref_DoAnimation = state_random(0, 1);
    ref_rand__next = cmp_random();
}

#define EACH(tries) \
    int k, i, x, y; \
    state_start(); \
    for (k = 0; k < STATES; k++) \
        for (state_set(k), i = 0; i < (tries); i++)

static void
run_ConnecTile(void)
{
    EACH(120) {
        short command = (short)(i % 5);
        int a, b;

        place(&x, &y);
        other_state();
        cmp_sync();
        a = ref_ConnecTile((short)x, (short)y, &ref_Map[x][y], command);
        b = ConnecTile((short)x, (short)y, &Map[x][y], command);
        cmp_result("command, place", command, x * WORLD_Y + y, a, b);
        cmp_check("command, place", command, x * WORLD_Y + y);
    }
}

/* Off the map: nothing is read through the address. */
static void
run_ConnecTile_outside(void)
{
    static const short xs[] = { -1, 0, 119, 120, -32768, 32767 };
    static const short ys[] = { -1, 0, 99, 100, 32767, -2 };
    int i, a, b;

    state_start();
    state_set(0);
    for (i = 0; i < 6 * 6 * 5; i++) {
        short x = xs[i % 6], y = ys[i / 6 % 6], command = (short)(i / 36);

        other_state();
        cmp_sync();
        a = ref_ConnecTile(x, y, &ref_Map[0][0], command);
        b = ConnecTile(x, y, &Map[0][0], command);
        cmp_result("x, y", x, y, a, b);
        cmp_check("x, y", x, y);
    }
}

#define RUN_LAY(name) \
static void \
run_##name(void) \
{ \
    EACH(100) { \
        int a, b; \
\
        place(&x, &y); \
        other_state(); \
        cmp_sync(); \
        a = ref_##name(x, y, &ref_Map[x][y]); \
        b = name(x, y, &Map[x][y]); \
        cmp_result("state, place", k, x * WORLD_Y + y, a, b); \
        cmp_check("state, place", k, x * WORLD_Y + y); \
    } \
}

RUN_LAY(_LayDoze)
RUN_LAY(_LayRoad)
RUN_LAY(_LayRail)
RUN_LAY(_LayWire)

/* Bridges and wires over water: water in the middle, dirt around it, and
 * on one side every tile there is, with and without its conductor and
 * other bits. Random maps seldom put the tiles that matter there. */
#define RUN_WATER(name) \
static void \
run_##name##_water(void) \
{ \
    int i, a, b; \
\
    state_start(); \
    state_set(0); \
    for (i = 0; i < 1024 * 4 * 2; i++) { \
        static const int dx[] = { 1, -1, 0, 0 }, dy[] = { 0, 0, 1, -1 }; \
        int tile = i % 1024, side = i / 1024 % 4, x = 60, y = 50, u, v; \
\
        for (u = -1; u <= 1; u++) \
            for (v = -1; v <= 1; v++) \
                ref_Map[x + u][y + v] = 0; \
        ref_Map[x][y] = (short)(2 + i % 3); \
        ref_Map[x + dx[side]][y + dy[side]] = \
            (short)(tile | (i / 4096 ? 0x7000 : 0)); \
        ref_TotalFunds = 100000; \
        ref_rand__next = cmp_random(); \
        cmp_sync(); \
        a = ref_##name(x, y, &ref_Map[x][y]); \
        b = name(x, y, &Map[x][y]); \
        cmp_result("tile, side", tile, side, a, b); \
        cmp_check("tile, side", tile, side); \
    } \
}

RUN_WATER(_LayRoad)
RUN_WATER(_LayRail)
RUN_WATER(_LayWire)

#define RUN_FIX(name) \
static void \
run_##name(void) \
{ \
    EACH(100) { \
        place(&x, &y); \
        other_state(); \
        cmp_sync(); \
        ref_##name(x, y, &ref_Map[x][y]); \
        name(x, y, &Map[x][y]); \
        cmp_check("state, place", k, x * WORLD_Y + y); \
    } \
}

RUN_FIX(_FixZone)
RUN_FIX(_FixSingle)

/* Every tile number, and some beyond. */
static void
run_checkBigZone(void)
{
    long id;

    state_start();
    for (id = -1100; id <= 1100; id++) {
        short rh = 7, rv = 7, h = 7, v = 7, a, b;

        cmp_sync();
        a = ref_checkBigZone((short)id, &rh, &rv);
        b = checkBigZone((short)id, &h, &v);
        cmp_result("id", id, 0, a, b);
        cmp_result("id, horizontal", id, 1, rh, h);
        cmp_result("id, vertical", id, 2, rv, v);
        cmp_check("id", id, 0);
    }
}

static void
run_checkSize(void)
{
    long t;

    state_start();
    for (t = -1100; t <= 1100; t++) {
        short a, b;

        cmp_sync();
        a = ref_checkSize((short)t);
        b = checkSize((short)t);
        cmp_result("tile", t, 0, a, b);
        cmp_check("tile", t, 0);
    }
}

#define RUN_RUBBLE(name) \
static void \
run_##name(void) \
{ \
    EACH(40) { \
        place(&x, &y); \
        if (i % 4 == 0) { /* beyond an edge, by up to 3 */ \
            x += state_random(-3, 3); \
            y += state_random(-3, 3); \
        } \
        other_state(); \
        cmp_sync(); \
        ref_##name((short)x, (short)y); \
        name((short)x, (short)y); \
        cmp_check("x, y", x, y); \
    } \
}

RUN_RUBBLE(put3x3Rubble)
RUN_RUBBLE(put4x4Rubble)
RUN_RUBBLE(put6x6Rubble)

/* With no view, as the bus calls it. A view needs the editor's windows. */
static void
run_DidTool(void)
{
    int i;

    state_start();
    for (i = 0; i < 20; i++) {
        cmp_sync();
        ref_DidTool(0, "Dozr", (short)i, (short)(i * 3));
        DidTool(0, "Dozr", (short)i, (short)(i * 3));
        cmp_check("try", i, 0);
    }
}

/* With a view, as the editor's tools call it. The original names the view
 * by its Tk window's path (Tk_PathName). Its view is 360 bytes with the
 * window at byte 216, and a window has its path at byte 32 (the pinned
 * headers, 32-bit). The port's view is named through seams.c. Neither is
 * in the engine's memory, and DidTool keeps neither. */
extern const void *cmp_view;
extern const char *cmp_view_name;

static void
run_DidTool_view(void)
{
    static const char *const names[] = { "Dozr", "Road", "Rail", "Wire" };
    static const char *const paths[] = { ".editor0.view", ".head0.editor1",
                                         "" };
    static void *ref_view[360 / 4], *ref_win[196 / 4];
    static int view;
    int i;

    state_start();
    for (i = 0; i < 48; i++) {
        const char *path = paths[i % 3];
        short x = (short)(i % 5 == 0 ? -1 - i : i * 7 % 130);
        short y = (short)(i % 7 == 0 ? 32767 - i : i * 11 % 110);

        ref_win[32 / 4] = (void *)path;
        ref_view[216 / 4] = ref_win;
        cmp_view = &view;
        cmp_view_name = path;
        cmp_sync();
        ref_DidTool(ref_view, (char *)names[i % 4], x, y);
        DidTool(&view, (char *)names[i % 4], x, y);
        cmp_check("try", i, 0);
    }
    cmp_view = 0;
}

/* Every kind of place: zone centres, the other parts of big zones, water,
 * the rest; and off the map. */
static void
run_bulldozer_tool(void)
{
    EACH(150) {
        int a, b;

        place(&x, &y);
        if (i % 3 == 0) {               /* a zone's centre, or part */
            ref_Map[x][y] = (short)(tiles[state_random(50, TILES - 1)] |
                                    (state_random(0, 1) ? ZONEBIT : 0) |
                                    0x1000 * state_random(0, 3));
        }
        if (i % 10 == 0) {
            x = state_random(0, 1) ? state_random(-2, -1) :
                state_random(WORLD_X, WORLD_X + 1);
            y = state_random(-2, WORLD_Y + 1);
        }
        other_state();
        cmp_sync();
        a = ref_bulldozer_tool(0, (short)x, (short)y);
        b = bulldozer_tool(0, (short)x, (short)y);
        cmp_result("state, place", k, x * WORLD_Y + y, a, b);
        cmp_check("state, place", k, x * WORLD_Y + y);
    }
}

const CmpCase cases_con[] = {
    { "ConnecTile", run_ConnecTile },
    { "ConnecTile", run_ConnecTile_outside },
    { "_LayDoze", run__LayDoze },
    { "_LayRoad", run__LayRoad },
    { "_LayRoad", run__LayRoad_water },
    { "_LayRail", run__LayRail },
    { "_LayRail", run__LayRail_water },
    { "_LayWire", run__LayWire },
    { "_LayWire", run__LayWire_water },
    { "_FixZone", run__FixZone },
    { "_FixSingle", run__FixSingle },
    { "checkBigZone", run_checkBigZone },
    { "checkSize", run_checkSize },
    { "put3x3Rubble", run_put3x3Rubble },
    { "put4x4Rubble", run_put4x4Rubble },
    { "put6x6Rubble", run_put6x6Rubble },
    { "DidTool", run_DidTool },
    { "DidTool", run_DidTool_view },
    { "bulldozer_tool", run_bulldozer_tool },
    { 0, 0 }
};
