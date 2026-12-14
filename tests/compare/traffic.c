/* SPDX-License-Identifier: GPL-3.0-or-later */
/* s_traf.c, and GetSprite, which it uses to send the police helicopter. */
#include <string.h>
#include "compare.h"
#include "state.h"

#define MAXDIS 30
#define COP 2
#define OBJN 9
#define LOMASK 1023
#define ZONEBIT 1024

extern short ref_PosStackN, ref_SMapXStack[MAXDIS + 1];
extern short ref_SMapYStack[MAXDIS + 1], ref_LDir, ref_Zsource;
extern Sprite *ref_GlobalSprites[OBJN];

extern int ref_MakeTraf(int), MakeTraf(int);
extern int ref_SetTrafMem(void), ref_PushPos(void), ref_PullPos(void);
extern void SetTrafMem(void), PushPos(void), PullPos(void);
extern int ref_FindPRoad(void), FindPRoad(void);
extern int ref_FindPTele(void), FindPTele(void);
extern int ref_TryDrive(void), TryDrive(void);
extern int ref_TryGo(int), TryGo(int);
extern int ref_GetFromMap(int), GetFromMap(int);
extern int ref_DriveDone(void), DriveDone(void);
extern int ref_RoadTest(int), RoadTest(int);
extern Sprite *ref_GetSprite(int), *GetSprite(int);
extern char *ref_NewPtr(int), *NewPtr(int);

/* The one helicopter, in each side's memory. Once a case, before
 * sprite_set. */
static Sprite *copter;

static void
sprite_start(void)
{
    copter = (Sprite *)ref_NewPtr(sizeof *copter);
    NewPtr(sizeof *copter);
}

static void
sprite_set(int k)
{
    memset(copter, 0, sizeof *copter);
    copter->type = COP;
    copter->frame = k & 1 ? 5 : 0;
    copter->control = k & 2 ? -1 : state_random(-2, 3);
    copter->dest_x = state_random(0, 1919);
    copter->dest_y = state_random(0, 1599);
    ref_GlobalSprites[COP] = k & 4 ? copter : 0;
}

/* A third of the time on the edge of the map. */
static void
random_place(void)
{
    ref_SMapX = (short)state_random(0, WORLD_X - 1);
    ref_SMapY = (short)state_random(0, WORLD_Y - 1);
    switch (state_random(0, 11)) {
    case 0: ref_SMapX = 0; break;
    case 1: ref_SMapX = WORLD_X - 1; break;
    case 2: ref_SMapY = 0; break;
    case 3: ref_SMapY = WORLD_Y - 1; break;
    }
}

static int
is_road(int tile)
{
    tile &= LOMASK;
    return tile >= 64 && tile <= 238 && !(tile >= 208 && tile < 221);
}

/* On a road, as a trip is, if a few tries find one. */
static void
road_place(void)
{
    int i;

    for (i = 0; i < 200; i++) {
        random_place();
        if (is_road(ref_Map[ref_SMapX][ref_SMapY]))
            return;
    }
}

/* As in play: from every zone of each map, for each kind of trip. The
 * traffic builds up, so busy roads and the helicopter are reached. */
static void
run_MakeTraf(void)
{
    int k, x, y, n = 0;

    state_start();
    sprite_start();
    for (k = 0; k < STATES; k++) {
        state_set(k);
        for (x = 0; x < WORLD_X; x++)
            for (y = 0; y < WORLD_Y; y++) {
                int a, b;

                if (!(ref_Map[x][y] & ZONEBIT) || (k >= CITIES && n++ % 20))
                    continue;
                ref_SMapX = (short)x;
                ref_SMapY = (short)y;
                sprite_set(state_random(0, 7));
                cmp_sync();
                a = ref_MakeTraf((x + y) % 3);
                b = MakeTraf((x + y) % 3);
                cmp_result("x, y", x, y, a, b);
                cmp_check("x, y", x, y);
            }
    }
}

static void
run_SetTrafMem(void)
{
    int k, i, j;

    state_start();
    sprite_start();
    for (k = 0; k < STATES; k++)
        for (i = 0; i < 40; i++) {
            state_set(k);
            for (j = 0; j <= MAXDIS; j++) {
                road_place();
                /* Some are off the map. */
                ref_SMapXStack[j] = (short)(ref_SMapX -
                                            (i % 8 ? 0 : 2));
                ref_SMapYStack[j] = (short)(ref_SMapY +
                                            (i % 8 == 1 ? 2 : 0));
                ref_TrfDensity[ref_SMapX >> 1][ref_SMapY >> 1] =
                    (unsigned char)(i % 2 ? state_random(185, 195) :
                                    state_random(0, 255));
            }
            ref_PosStackN = (short)(i % 31);
            sprite_set(state_random(0, 7));
            cmp_sync();
            ref_SetTrafMem();
            SetTrafMem();
            cmp_check("state, run", k, i);
        }
}

static void
random_stack(int n)
{
    int i;

    for (i = 0; i <= MAXDIS; i++) {
        ref_SMapXStack[i] = (short)state_random(-5, WORLD_X + 5);
        ref_SMapYStack[i] = (short)state_random(-5, WORLD_Y + 5);
    }
    ref_PosStackN = (short)n;
    random_place();
}

static void
run_PushPos(void)
{
    int n;

    for (n = 0; n < MAXDIS; n++) {
        random_stack(n);
        cmp_sync();
        ref_PushPos();
        PushPos();
        cmp_check("height", n, 0);
    }
}

static void
run_PullPos(void)
{
    int n;

    for (n = 0; n <= MAXDIS; n++) {
        random_stack(n);
        cmp_sync();
        ref_PullPos();
        PullPos();
        cmp_check("height", n, 0);
    }
}

/* The functions that only look around a place. */
static void
run_place(int (*ref)(void), int (*port)(void), int thin)
{
    int k, i;

    state_start();
    for (k = 0; k < STATES; k++) {
        state_set(k);
        for (i = 0; i < 100; i++) {
            int a, b, j;

            random_place();
            /* Few roads or aerials, so that each one's place matters. */
            for (j = 0; thin && j < 49; j++) {
                int x = ref_SMapX + j % 7 - 3, y = ref_SMapY + j / 7 - 3;

                if (x >= 0 && x < WORLD_X && y >= 0 && y < WORLD_Y)
                    ref_Map[x][y] = (short)(state_random(0, 9) ? 0 :
                        i % 2 ? state_random(60, 245) :
                        state_random(840, 855));
            }
            ref_Zsource = (short)(i % 3);
            cmp_sync();
            a = ref();
            b = port();
            cmp_result("state, place", k, i, a, b);
            cmp_check("state, place", k, i);
        }
    }
}

static void run_FindPRoad(void) { run_place(ref_FindPRoad, FindPRoad, 0); }
static void run_FindPRoad_thin(void) { run_place(ref_FindPRoad, FindPRoad, 1); }
static void run_FindPTele(void) { run_place(ref_FindPTele, FindPTele, 0); }
static void run_FindPTele_thin(void) { run_place(ref_FindPTele, FindPTele, 1); }
static void run_DriveDone(void) { run_place(ref_DriveDone, DriveDone, 0); }

/* Each end of each kind of trip's range, on each side in turn. */
static void
run_DriveDone_ends(void)
{
    static const short ends[] = { 249, 423, 698, 816 };
    static const int dx[] = { 0, 1, 0, -1 }, dy[] = { -1, 0, 1, 0 };
    int i, d, e, z;

    state_start();
    state_set(0);
    for (i = 0; i < 20; i++)
        for (z = 0; z < 3; z++)
            for (e = 0; e < 12; e++)
                for (d = 0; d < 4; d++) {
                    int j, a, b;

                    random_place();
                    for (j = 0; j < 4; j++) {
                        int x = ref_SMapX + dx[j], y = ref_SMapY + dy[j];

                        if (x >= 0 && x < WORLD_X && y >= 0 && y < WORLD_Y)
                            ref_Map[x][y] = (short)(j == d ?
                                ends[e / 3] + e % 3 - 1 : 0);
                    }
                    ref_Zsource = (short)z;
                    cmp_sync();
                    a = ref_DriveDone();
                    b = DriveDone();
                    cmp_result("kind, tile", z, ends[e / 3] + e % 3 - 1,
                               a, b);
                    cmp_check("kind, tile", z, ends[e / 3] + e % 3 - 1);
                }
}

static void
run_TryDrive(void)
{
    int k, i;

    state_start();
    for (k = 0; k < STATES; k++) {
        state_set(k);
        for (i = 0; i < 100; i++) {
            int a, b;

            road_place();
            ref_Zsource = (short)(i % 3);
            ref_PosStackN = 0;
            cmp_sync();
            a = ref_TryDrive();
            b = TryDrive();
            cmp_result("state, trip", k, i, a, b);
            cmp_check("state, trip", k, i);
        }
    }
}

/* A short road with one tile at its end that is, or just isn't, what the
 * trip is looking for. */
static void
run_TryDrive_ends(void)
{
    static const short ends[] = { 249, 423, 698, 816 };
    int i, e, z, x, y;

    state_start();
    state_set(0);
    for (i = 0; i < 10; i++)
        for (z = 0; z < 3; z++)
            for (e = 0; e < 12; e++) {
                int a, b, left = state_random(0, 1) ? 0 : 20;
                int tile = ends[e / 3] + e % 3 - 1;

                for (x = left; x < left + 12; x++)
                    for (y = 49; y < 52; y++)
                        ref_Map[x][y] = 0;
                for (x = left; x < left + 6; x++)
                    ref_Map[x][50] = 66;
                ref_Map[left + 6][50] = (short)tile;
                ref_SMapX = (short)left;
                ref_SMapY = 50;
                ref_Zsource = (short)z;
                ref_PosStackN = 0;
                cmp_sync();
                a = ref_TryDrive();
                b = TryDrive();
                cmp_result("kind, tile", z, tile, a, b);
                cmp_check("kind, tile", z, tile);
            }
}

static void
run_TryGo(void)
{
    int k, i;

    state_start();
    for (k = 0; k < STATES; k++) {
        state_set(k);
        for (i = 0; i < 180; i++) {
            int a, b;

            road_place();
            ref_LDir = (short)(i % 6);
            ref_PosStackN = (short)state_random(0, MAXDIS - 1);
            cmp_sync();
            a = ref_TryGo(i % MAXDIS);
            b = TryGo(i % MAXDIS);
            cmp_result("state, step", k, i, a, b);
            cmp_check("state, step", k, i);
        }
    }
}

static void
run_GetFromMap(void)
{
    int k, i, dir;

    state_start();
    for (k = 0; k < STATES; k += 3) {
        state_set(k);
        for (i = 0; i < 100; i++) {
            random_place();
            for (dir = -1; dir < 6; dir++) {
                int a, b;

                cmp_sync();
                a = ref_GetFromMap(dir);
                b = GetFromMap(dir);
                cmp_result("state, direction", k, dir, a, b);
                cmp_check("state, direction", k, dir);
            }
        }
    }
}

static void
run_RoadTest(void)
{
    long x;

    for (x = -33000; x < 66000; x++) {
        int a, b;

        if (x % 1000 == 0)
            cmp_sync();
        a = ref_RoadTest((int)x);
        b = RoadTest((int)x);
        cmp_result("tile", x, 0, a, b);
        if (x % 1000 == 999)
            cmp_check("tile", x, 0);
    }
}

static void
run_GetSprite(void)
{
    int k, type;

    sprite_start();
    for (k = 0; k < 8; k++)
        for (type = 0; type < OBJN; type++) {
            Sprite *a, *b;

            sprite_set(k);
            cmp_sync();
            a = ref_GetSprite(type);
            b = GetSprite(type);
            cmp_pointer("sprite, type", k, type, a, b);
            cmp_check("sprite, type", k, type);
        }
}

const CmpCase cases_traffic[] = {
    { "MakeTraf", run_MakeTraf },
    { "SetTrafMem", run_SetTrafMem },
    { "PushPos", run_PushPos },
    { "PullPos", run_PullPos },
    { "FindPRoad", run_FindPRoad },
    { "FindPRoad", run_FindPRoad_thin },
    { "FindPTele", run_FindPTele },
    { "FindPTele", run_FindPTele_thin },
    { "TryDrive", run_TryDrive },
    { "TryDrive", run_TryDrive_ends },
    { "TryGo", run_TryGo },
    { "GetFromMap", run_GetFromMap },
    { "DriveDone", run_DriveDone },
    { "DriveDone", run_DriveDone_ends },
    { "RoadTest", run_RoadTest },
    { "GetSprite", run_GetSprite },
    { 0, 0 }
};
