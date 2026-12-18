/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The map generator, s_gen.c. GenerateNewCity and GenerateSomeCity wait
 * for DoSimInit. */
#include "compare.h"
#include "state.h"

extern short ref_XStart, ref_YStart, ref_MapX, ref_MapY;
extern short ref_Dir, ref_LastDir;
extern int ref_TreeLevel, ref_LakeLevel, ref_CurveLevel, ref_CreateIsland;

extern int ref_ERand(short), ERand(short);
extern int ref_GenerateMap(int);
extern void GenerateMap(int);
extern int ref_ClearMap(void);
extern void ClearMap(void);
extern int ref_ClearUnnatural(void);
extern void ClearUnnatural(void);
extern int ref_MakeNakedIsland(void);
extern void MakeNakedIsland(void);
extern int ref_MakeIsland(void);
extern void MakeIsland(void);
extern int ref_MakeLakes(void);
extern void MakeLakes(void);
extern int ref_GetRandStart(void);
extern void GetRandStart(void);
extern int ref_MoveMap(short);
extern void MoveMap(short);
extern int ref_TreeSplash(short, short);
extern void TreeSplash(short, short);
extern int ref_DoTrees(void);
extern void DoTrees(void);
extern int ref_SmoothRiver(void);
extern void SmoothRiver(void);
extern int ref_IsTree(int), IsTree(int);
extern int ref_SmoothTrees(void);
extern void SmoothTrees(void);
extern int ref_DoRivers(void);
extern void DoRivers(void);
extern int ref_DoBRiv(void);
extern void DoBRiv(void);
extern int ref_DoSRiv(void);
extern void DoSRiv(void);
extern int ref_PutOnMap(short, short, short);
extern void PutOnMap(short, short, short);
extern int ref_BRivPlop(void);
extern void BRivPlop(void);
extern int ref_SRivPlop(void);
extern void SRivPlop(void);
extern int ref_SmoothWater(void);
extern void SmoothWater(void);

/* A level as the original's Tcl commands could set it: -1 (random), 0
 * (none), or a level up to 100. Below -10 a river's Rand would divide by
 * zero, in both. */
static int
level(void)
{
    switch (state_random(0, 3)) {
    case 0: return -1;
    case 1: return 0;
    default: return state_random(1, 100);
    }
}

/* A place on the map, at its edges, or a little off it. */
static short
place(int size)
{
    switch (state_random(0, 4)) {
    case 0: return (short)state_random(-12, 3);
    case 1: return (short)state_random(size - 4, size + 12);
    default: return (short)state_random(0, size - 1);
    }
}

/* State k, with new settings and a new walker. */
static void
set(int k)
{
    state_set(k);
    ref_TreeLevel = level();
    ref_LakeLevel = level();
    ref_CurveLevel = level();
    ref_CreateIsland = state_random(-2, 2);
    ref_XStart = place(WORLD_X);
    ref_YStart = place(WORLD_Y);
    ref_MapX = place(WORLD_X);
    ref_MapY = place(WORLD_Y);
    ref_Dir = (short)state_random(-20, 20);
    ref_LastDir = (short)state_random(-20, 20);
}

#define ROUNDS 4

static void
whole(int (*ref)(void), void (*port)(void))
{
    int k, i;

    state_start();
    for (k = 0; k < STATES; k++)
        for (i = 0; i < ROUNDS; i++) {
            set(k);
            cmp_sync();
            ref();
            port();
            cmp_check("state, round", k, i);
        }
}

static void run_ClearMap(void) { whole(ref_ClearMap, ClearMap); }
static void run_ClearUnnatural(void) { whole(ref_ClearUnnatural, ClearUnnatural); }
static void run_MakeNakedIsland(void) { whole(ref_MakeNakedIsland, MakeNakedIsland); }
static void run_MakeIsland(void) { whole(ref_MakeIsland, MakeIsland); }
static void run_MakeLakes(void) { whole(ref_MakeLakes, MakeLakes); }
static void run_GetRandStart(void) { whole(ref_GetRandStart, GetRandStart); }
static void run_DoTrees(void) { whole(ref_DoTrees, DoTrees); }
static void run_SmoothRiver(void) { whole(ref_SmoothRiver, SmoothRiver); }
static void run_SmoothTrees(void) { whole(ref_SmoothTrees, SmoothTrees); }
static void run_DoRivers(void) { whole(ref_DoRivers, DoRivers); }
static void run_DoBRiv(void) { whole(ref_DoBRiv, DoBRiv); }
static void run_DoSRiv(void) { whole(ref_DoSRiv, DoSRiv); }
static void run_BRivPlop(void) { whole(ref_BRivPlop, BRivPlop); }
static void run_SRivPlop(void) { whole(ref_SRivPlop, SRivPlop); }
static void run_SmoothWater(void) { whole(ref_SmoothWater, SmoothWater); }

/* Each state with several seeds, settings and islands. */
static void
run_GenerateMap(void)
{
    int k, i;

    state_start();
    for (k = 0; k < STATES; k++)
        for (i = 0; i < ROUNDS * 2; i++) {
            int r = (int)cmp_random();

            set(k);
            cmp_sync();
            ref_GenerateMap(r);
            GenerateMap(r);
            cmp_check("state, round", k, i);
        }
}

/* Every limit a short can hold but -1, where Rand divides by zero. */
static void
run_ERand(void)
{
    long limit;
    int k;

    state_start();
    state_set(0);
    for (limit = -32768L; limit <= 32767L; limit++) {
        if (limit == -1)
            continue;
        if ((limit & 255) == 0) {
            ref_rand__next = cmp_random();
            cmp_sync();
        }
        for (k = 0; k < 8; k++) {
            int a = ref_ERand((short)limit);
            int b = ERand((short)limit);

            cmp_result("limit, call", limit, k, a, b);
        }
        if ((limit & 255) == 255)
            cmp_check("limit", limit, 0);
    }
}

/* Every direction a short can hold, from places on and off the map. */
static void
run_MoveMap(void)
{
    long dir;

    state_start();
    state_set(0);
    for (dir = -32768L; dir <= 32767L; dir++) {
        ref_MapX = (short)(cmp_random() & 0xffff);
        ref_MapY = (short)(cmp_random() & 0xffff);
        cmp_sync();
        ref_MoveMap((short)dir);
        MoveMap((short)dir);
        cmp_check("dir", dir, 0);
    }
}

static void
run_TreeSplash(void)
{
    int k, i;

    state_start();
    for (k = 0; k < STATES; k++)
        for (i = 0; i < ROUNDS * 4; i++) {
            short x, y;

            set(k);
            x = place(WORLD_X);
            y = place(WORLD_Y);
            cmp_sync();
            ref_TreeSplash(x, y);
            TreeSplash(x, y);
            cmp_check("state, round", k, i);
        }
}

/* Every cell value from below a short's to above it. */
static void
run_IsTree(void)
{
    long cell;

    state_start();
    state_set(0);
    cmp_sync();
    for (cell = -70000L; cell <= 70000L; cell++) {
        int a = ref_IsTree((int)cell);
        int b = IsTree((int)cell);

        cmp_result("cell", cell, 0, a, b);
    }
    cmp_check("cells", 0, 0);
}

/* Every kind of water and land under every character, at offsets on and
 * off the map. */
static void
run_PutOnMap(void)
{
    int k, i;

    state_start();
    for (k = 0; k < STATES; k++)
        for (i = 0; i < 64; i++) {
            short c, dx, dy;
            int x, y;

            set(k);
            switch (state_random(0, 2)) {
            case 0: c = (short)state_random(0, 5); break;
            case 1: c = (short)state_random(0, 1023); break;
            default: c = (short)(cmp_random() & 0xffff); break;
            }
            dx = (short)state_random(-12, 12);
            dy = (short)state_random(-12, 12);
            x = ref_MapX + dx;
            y = ref_MapY + dy;
            if (x >= 0 && x < WORLD_X && y >= 0 && y < WORLD_Y
                && state_random(0, 1)) {
                switch (state_random(0, 3)) {
                case 0: ref_Map[x][y] = 0; break;
                case 1: ref_Map[x][y] = (short)(2 | (state_random(0, 63) << 10)); break;
                case 2: ref_Map[x][y] = (short)(4 | (state_random(0, 63) << 10)); break;
                default: ref_Map[x][y] = (short)state_random(1, 65535); break;
                }
            }
            cmp_sync();
            ref_PutOnMap(c, dx, dy);
            PutOnMap(c, dx, dy);
            cmp_check("state, round", k, i);
        }
}

const CmpCase cases_gen[] = {
    { "ERand", run_ERand },
    { "GenerateMap", run_GenerateMap },
    { "ClearMap", run_ClearMap },
    { "ClearUnnatural", run_ClearUnnatural },
    { "MakeNakedIsland", run_MakeNakedIsland },
    { "MakeIsland", run_MakeIsland },
    { "MakeLakes", run_MakeLakes },
    { "GetRandStart", run_GetRandStart },
    { "MoveMap", run_MoveMap },
    { "TreeSplash", run_TreeSplash },
    { "DoTrees", run_DoTrees },
    { "SmoothRiver", run_SmoothRiver },
    { "IsTree", run_IsTree },
    { "SmoothTrees", run_SmoothTrees },
    { "DoRivers", run_DoRivers },
    { "DoBRiv", run_DoBRiv },
    { "DoSRiv", run_DoSRiv },
    { "PutOnMap", run_PutOnMap },
    { "BRivPlop", run_BRivPlop },
    { "SRivPlop", run_SRivPlop },
    { "SmoothWater", run_SmoothWater },
    { 0, 0 }
};
