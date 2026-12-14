/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The map scan: MapScan and what it calls in s_sim.c, with DoZone (s_zone.c)
 * and DoFlood (s_disast.c). */
#include "compare.h"
#include "state.h"

#define LOMASK 1023
#define ZONEBIT 1024
#define SHI 4

extern short ref_CChr, ref_CChr9, ref_NeedHosp, ref_NeedChurch;
extern short ref_RValve, ref_CValve, ref_IValve;
extern short ref_RoadEffect, ref_PoliceEffect, ref_FireEffect;
extern short ref_NewPower, ref_GameLevel, ref_NoDisasters, ref_FloodCnt;
extern short *ref_PowerMap;
extern long ref_CityTime;
extern int ref_PowerStackNum;
extern int ref_sim_rand(void);

extern int ref_MapScan(int, int);
extern void MapScan(int, int);
extern int ref_DoSPZone(short);
extern void DoSPZone(short);
extern int ref_DrawStadium(int);
extern void DrawStadium(int);
extern int ref_CoalSmoke(int, int), ref_DoMeltdown(int, int);
extern void CoalSmoke(int, int), DoMeltdown(int, int);
extern int ref_FireZone(int, int, int);
extern void FireZone(int, int, int);
extern int ref_DoBridge(void), DoBridge(void);
extern int ref_GetBoatDis(void), GetBoatDis(void);

#define NOARGS(name) extern int ref_##name(void); extern void name(void);
NOARGS(DoNilPower) NOARGS(DoRail) NOARGS(DoRadTile) NOARGS(DoRoad)
NOARGS(DoFire) NOARGS(DoAirport) NOARGS(DoZone) NOARGS(DoFlood)

/* The centres of the special zones: port, airport, coal plant, fire and
 * police stations, stadium with and without a game, nuclear plant. */
static const short specials[] = { 698, 716, 750, 765, 774, 784, 800, 816 };

static int
is_special(int tile)
{
    int i;

    for (i = 0; i < 8; i++)
        if ((tile & LOMASK) == specials[i])
            return 1;
    return 0;
}

/* Where the tools can put a building's centre: the stations (765, 774) are 3 x 3 and
 * the rest 4 x 4 (or 6 x 6). Nearer the edge than that, the original
 * would draw off the map (BUG-010). */
static int
has_room(int tile, int x, int y)
{
    int far = (tile & LOMASK) == 765 ||
              (tile & LOMASK) == 774 ? 2 : 3;

    return x >= 1 && x <= WORLD_X - far && y >= 1 && y <= WORLD_Y - far;
}

/* A generator state whose next number has none of these bits: the rare
 * things happen often. */
static void
seed_for(int mask)
{
    unsigned long seed;

    do {
        seed = cmp_random();
        ref_rand__next = seed;
    } while (ref_sim_rand() & mask);
    ref_rand__next = seed;
}

static void
next_map(int k)
{
    int i, x, y;

    state_set(k);
    for (i = 0; i < 850; i++)
        ref_PowerMap[i] = (short)(cmp_random() >> 16);
    for (x = 0; x < WORLD_X; x++)
        for (y = 0; y < WORLD_Y; y++)
            if (is_special(ref_Map[x][y]) && !has_room(ref_Map[x][y], x, y))
                ref_Map[x][y] &= ~ZONEBIT;
}

/* Everything but the map that the scan depends on. */
static void
next_globals(void)
{
    world_random(1);
    ref_RValve = (short)state_random(-2000, 2000);
    ref_CValve = (short)state_random(-1500, 1500);
    ref_IValve = (short)state_random(-1500, 1500);
    ref_NeedHosp = (short)state_random(-1, 1);
    ref_NeedChurch = (short)state_random(-1, 1);
    ref_RoadEffect = (short)state_random(0, 32);
    ref_PoliceEffect = (short)state_random(0, 1000);
    ref_FireEffect = (short)state_random(0, 1000);
    ref_NewPower = (short)state_random(0, 1);
    ref_GameLevel = (short)state_random(0, 2);
    ref_NoDisasters = (short)state_random(0, 1);
    ref_FloodCnt = (short)(state_random(0, 1) * state_random(1, 30));
    ref_PowerStackNum = state_random(0, 2000);
    ref_CityTime = state_random(0, 1) ? state_random(0, 99999) :
                   32L * state_random(0, 999);
}

/* The scan looks at a tile. */
static void
look_at(int x, int y)
{
    ref_SMapX = (short)x;
    ref_SMapY = (short)y;
    ref_CChr = ref_Map[x][y];
    ref_CChr9 = (short)(ref_CChr & LOMASK);
}

/* ... one of the map's from low to high, or one put there. */
static void
look_for(int low, int high, int i)
{
    int j, x = 0, y = 0;

    for (j = 0; j < 300; j++) {
        int tile;

        x = state_random(0, WORLD_X - 1);
        y = state_random(0, WORLD_Y - 1);
        if (j % 8 == 0)
            x = state_random(0, 1) ? 0 : WORLD_X - 1;
        if (j % 8 == 1)
            y = state_random(0, 1) ? 0 : WORLD_Y - 1;
        tile = ref_Map[x][y] & LOMASK;
        if (i % 2 && tile >= low && tile <= high)
            break;
        if (i % 2 == 0)
            break;
    }
    if ((ref_Map[x][y] & LOMASK) < low || (ref_Map[x][y] & LOMASK) > high)
        ref_Map[x][y] = (short)(state_random(low, high) |
                                (state_random(0, 63) << 10 & ~ZONEBIT));
    look_at(x, y);
}

#define EACH(count) \
    int k, i; \
    sprites_start(); \
    for (k = 0; k < STATES; k++) \
        for (next_map(k), i = 0; i < count; i++)

/* An eighth of the map at a time, as Simulate does, and twice over, so the
 * second scan starts from what the first left. */
static void
run_MapScan(void)
{
    EACH(16) {
        next_globals();
        cmp_sync();
        ref_MapScan(i % 8 * 15, (i % 8 + 1) * 15);
        MapScan(i % 8 * 15, (i % 8 + 1) * 15);
        cmp_check("state, part", k, i);
    }
}

/* A few columns with nothing, or at most three tiles, so that what the scan
 * leaves in SMapX, SMapY, CChr and CChr9 comes from any kind of tile, from
 * any column, or from before. */
static void
run_MapScan_bare(void)
{
    static const short low[] = { 1, 48, 52, 56, 64, 208, 224, 240, 860 };
    static const short high[] = { 47, 51, 55, 63, 207, 223, 239, 248, 867 };
    EACH(60) {
        int x, y, j, kind, from = state_random(0, WORLD_X - 4);

        next_globals();
        for (x = from; x < from + 4; x++)
            for (y = 0; y < WORLD_Y; y++)
                ref_Map[x][y] = 0;
        for (j = state_random(0, 3); j > 0; j--) {
            kind = state_random(0, 8);
            ref_Map[state_random(from, from + 3)][state_random(0, WORLD_Y - 1)] =
                (short)(state_random(low[kind], high[kind]) |
                        (state_random(0, 63) << 10 & ~ZONEBIT));
        }
        ref_SMapX = (short)state_random(0, WORLD_X - 1);
        ref_SMapY = (short)state_random(0, WORLD_Y - 1);
        ref_CChr = (short)(cmp_random() >> 16);
        ref_CChr9 = (short)(ref_CChr & LOMASK);
        j = state_random(0, 4);
        cmp_sync();
        ref_MapScan(from, from + j);
        MapScan(from, from + j);
        cmp_check("from, columns", from, j);
    }
}

static void
run_DoNilPower(void)
{
    EACH(2) {
        next_globals();
        next_map(k);
        cmp_sync();
        ref_DoNilPower();
        DoNilPower();
        cmp_check("state", k, i);
    }
}

#define RUN(name, count, low, high, mask) \
static void \
run_##name(void) \
{ \
    EACH(count) { \
        next_globals(); \
        look_for(low, high, i); \
        if (i % 4 < 2) \
            seed_for(mask); \
        cmp_sync(); \
        ref_##name(); \
        name(); \
        cmp_check("state, tile", k, ref_CChr9); \
    } \
}

RUN(DoRail, 200, 224, 239, 511)
RUN(DoRadTile, 100, 52, 52, 4095)
RUN(DoRoad, 300, 64, 207, 511)

/* Beside what floods and what doesn't: the tiles either side of each limit
 * most of all. */
static void
run_DoFlood(void)
{
    EACH(200) {
        int j;

        next_globals();
        look_for(48, 51, i);
        for (j = 0; j < 4 && i % 3; j++) {
            int x = ref_SMapX + (j == 0) - (j == 1);
            int y = ref_SMapY + (j == 2) - (j == 3);

            if (x >= 0 && x < WORLD_X && y >= 0 && y < WORLD_Y)
                ref_Map[x][y] = (short)(state_random(0, 2) ?
                    state_random(42, 49) :
                    state_random(0, 959) | state_random(0, 63) << 10);
        }
        if (i % 4 < 2)
            seed_for(i % 4 ? 7 : 15);
        cmp_sync();
        ref_DoFlood();
        DoFlood();
        cmp_check("state, try", k, i);
    }
}

/* Beside zones and what burns. */
static void
run_DoFire(void)
{
    EACH(100) {
        int j;

        next_globals();
        look_for(56, 63, i);
        for (j = 0; j < 4 && i % 3; j++) {
            int x = ref_SMapX + (j == 0) - (j == 1);
            int y = ref_SMapY + (j == 2) - (j == 3);

            if (x >= 0 && x < WORLD_X && y >= 0 && y < WORLD_Y)
                ref_Map[x][y] = (short)(state_random(600, 820) |
                                        8192 | state_random(0, 1) << 10);
        }
        ref_FireRate[ref_SMapX >> 3][ref_SMapY >> 3] =
            (short)(state_random(0, 1) ? state_random(-1, 1) :
                    state_random(0, 1) * 80 + state_random(19, 22));
        if (i % 4 < 2)
            seed_for(7);
        cmp_sync();
        ref_DoFire();
        DoFire();
        cmp_check("state, try", k, i);
    }
}

static void
run_FireZone(void)
{
    EACH(200) {
        int x = state_random(0, WORLD_X - 1), y = state_random(0, WORLD_Y - 1);
        int tile = (i % 2 ? specials[i / 2 % 8] : state_random(0, 959)) |
                   state_random(0, 63) << 10;

        if (i % 5 == 0)
            x = state_random(0, 1) ? 0 : WORLD_X - 1 - state_random(0, 4);
        if (i % 5 == 1)
            y = state_random(0, 1) ? 0 : WORLD_Y - 1 - state_random(0, 4);
        if (i % 7 == 0)
            tile = state_random(692, 694);
        cmp_sync();
        ref_FireZone(x, y, tile);
        FireZone(x, y, tile);
        cmp_check("x, y", x, y);
    }
}

/* Ships near and far, shown and not. */
static void
run_GetBoatDis(void)
{
    EACH(100) {
        int j;

        next_globals();
        ref_SMapX = (short)state_random(0, WORLD_X - 1);
        ref_SMapY = (short)state_random(0, WORLD_Y - 1);
        for (j = 0; j < SPRITES; j += 2 + i % 3)
            ref_made[j]->type = SHI;
        cmp_sync();
        cmp_result("state, try", k, i, ref_GetBoatDis(), GetBoatDis());
        cmp_check("state, try", k, i);
    }
}

/* A bridge tile, open or closed, over a river with a channel and parts of
 * bridges, and a ship about as far off as matters. */
static void
run_DoBridge(void)
{
    static const short parts[] = { 2, 4, 64, 65, 79, 95, 828, 829, 830, 831,
                                   948, 949, 950, 951 };
    EACH(300) {
        static const short bridges[] = { 79, 95, 64, 65 };
        int dx, dy, bits = i % 2 ? 0 : 4096, a, b;
        int x = state_random(0, WORLD_X - 1), y = state_random(0, WORLD_Y - 1);

        next_globals();
        if (i % 6 == 0)
            x = state_random(0, 1) ? state_random(0, 1) :
                WORLD_X - 1 - state_random(0, 1);
        if (i % 6 == 1)
            y = state_random(0, 1) ? state_random(0, 1) :
                WORLD_Y - 1 - state_random(0, 1);
        for (dx = -2; dx <= 2; dx++)
            for (dy = -2; dy <= 2; dy++)
                if (x + dx >= 0 && x + dx < WORLD_X && y + dy >= 0 &&
                    y + dy < WORLD_Y)
                    ref_Map[x + dx][y + dy] =
                        (short)(parts[state_random(0, 13)] | bits);
        if (state_random(0, 2) && x < WORLD_X - 1)
            ref_Map[x + 1][y] = 4;
        if (state_random(0, 2) && y > 0)
            ref_Map[x][y - 1] = 4;
        ref_Map[x][y] = (short)((i % 5 ? bridges[i % 4] :
                                 state_random(64, 206)) | bits);
        look_at(x, y);
        for (dx = 0; dx < SPRITES; dx++)
            if (ref_made[dx]->type == SHI)
                ref_made[dx]->frame = 0;
        ref_made[3]->type = SHI;
        ref_made[3]->frame = state_random(0, 3);
        ref_made[3]->x_hot = ref_made[3]->y_hot = 0;
        ref_made[3]->x = x * 16 + 8 + state_random(290, 345);
        ref_made[3]->y = y * 16 + 8;
        cmp_sync();
        a = ref_DoBridge();
        b = DoBridge();
        cmp_result("state, try", k, i, a, b);
        cmp_check("state, try", k, i);
    }
}

/* One of the special zones, with room round it. */
static void
put_special(int i)
{
    int x = state_random(1, WORLD_X - 3), y = state_random(1, WORLD_Y - 3);

    if (i % 5 == 0)
        x = state_random(0, 1) ? 1 : WORLD_X - 3;
    if (i % 5 == 1)
        y = state_random(0, 1) ? 1 : WORLD_Y - 3;
    ref_Map[x][y] = (short)(specials[i % 8] | ZONEBIT |
                            state_random(0, 63) << 10);
    /* The airport's radar, still or turning, or something else. */
    if (state_random(0, 1))
        ref_Map[x + 1][y - 1] = (short)(711 | state_random(0, 63) << 10);
    look_at(x, y);
}

static void
run_DoSPZone(void)
{
    EACH(160) {
        short power = (short)state_random(0, 1);

        next_globals();
        put_special(i);
        /* A nuclear plant melts down now and then: that takes memory. */
        if (i % 32 == 7) {
            unsigned long seed;

            do {
                seed = cmp_random();
                ref_rand__next = seed;
            } while (ref_sim_rand() % 10001);
            ref_rand__next = seed;
        }
        cmp_sync();
        ref_DoSPZone(power);
        DoSPZone(power);
        cmp_check("state, tile", k, specials[i % 8]);
    }
}

/* Every kind of zone, from the map or put there. */
static void
run_DoZone(void)
{
    EACH(200) {
        next_globals();
        if (i % 4 == 0)
            put_special(i / 4);
        else {
            static const short ends[] = { 408, 409, 418, 422, 423, 427, 611,
                                          612, 616, 692, 693, 694, 244, 265 };

            look_for(240, 692, i);
            if (i % 4 == 2)
                ref_Map[ref_SMapX][ref_SMapY] =
                    (short)(ends[state_random(0, 13)] |
                            state_random(0, 63) << 10);
            ref_Map[ref_SMapX][ref_SMapY] |= ZONEBIT;
            look_at(ref_SMapX, ref_SMapY);
        }
        cmp_sync();
        ref_DoZone();
        DoZone();
        cmp_check("state, tile", k, ref_CChr9);
    }
}

static void
run_DrawStadium(void)
{
    EACH(20) {
        put_special(i);
        cmp_sync();
        ref_DrawStadium(i % 2 ? 784 : 800);
        DrawStadium(i % 2 ? 784 : 800);
        cmp_check("state, try", k, i);
    }
}

static void
run_DoAirport(void)
{
    EACH(100) {
        next_globals();
        put_special(1);
        cmp_sync();
        ref_DoAirport();
        DoAirport();
        cmp_check("state, try", k, i);
    }
}

static void
run_CoalSmoke(void)
{
    EACH(20) {
        int x = state_random(1, WORLD_X - 3), y = state_random(1, WORLD_Y - 3);

        cmp_sync();
        ref_CoalSmoke(x, y);
        CoalSmoke(x, y);
        cmp_check("x, y", x, y);
    }
}

static void
run_DoMeltdown(void)
{
    EACH(5) {
        next_globals();
        put_special(i);
        cmp_sync();
        ref_DoMeltdown(ref_SMapX, ref_SMapY);
        DoMeltdown(ref_SMapX, ref_SMapY);
        cmp_check("state, try", k, i);
    }
}

#define CASE(name) { #name, run_##name }

const CmpCase cases_mapscan[] = {
    CASE(MapScan), { "MapScan", run_MapScan_bare }, CASE(DoNilPower), CASE(DoRail), CASE(DoRadTile),
    CASE(DoRoad), CASE(DoBridge), CASE(GetBoatDis), CASE(DoFire),
    CASE(FireZone), CASE(DoSPZone), CASE(DrawStadium), CASE(DoAirport),
    CASE(CoalSmoke), CASE(DoMeltdown), CASE(DoZone), CASE(DoFlood),
    { 0, 0 }
};
