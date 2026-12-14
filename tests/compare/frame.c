/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What a frame does besides the scans: animateTiles (g_ani.c), and
 * ClearCensus (s_sim.c). */
#include "compare.h"
#include "state.h"

#define COUNTS 20

extern int ref_animateTiles(void), ref_ClearCensus(void);
extern void animateTiles(void), ClearCensus(void);

extern short ref_PwrdZCnt, ref_unPwrdZCnt, ref_FirePop, ref_RoadTotal;
extern short ref_RailTotal, ref_ResPop, ref_ComPop, ref_IndPop, ref_ResZPop;
extern short ref_ComZPop, ref_IndZPop, ref_HospPop, ref_ChurchPop;
extern short ref_PolicePop, ref_FireStPop, ref_StadiumPop, ref_CoalPop;
extern short ref_NuclearPop, ref_PortPop, ref_APortPop;
extern int ref_PowerStackNum;

/* The same map again and again, as in play. */
static void
run_animateTiles(void)
{
    int k, i;

    state_start();
    for (k = 0; k < STATES; k++) {
        state_set(k);
        for (i = 0; i < 12; i++) {
            cmp_sync();
            ref_animateTiles();
            animateTiles();
            cmp_check("state, frame", k, i);
        }
    }
}

/* Every tile number, with every set of bits, as the first and as the second
 * tile of a pair: the port takes two at a time. */
static void
run_animateTiles_all(void)
{
    long v;
    int half;

    state_start();
    for (half = 0; half < 2; half++)
        for (v = 0; v < 65536L; v += 12000) {
            int x, y;

            for (x = 0; x < WORLD_X; x++)
                for (y = 0; y < WORLD_Y; y++)
                    ref_Map[x][y] = (short)(v + x * WORLD_Y + y + half);
            cmp_sync();
            ref_animateTiles();
            animateTiles();
            cmp_check("from tile", v + half, 0);
        }
}

/* One animated tile on a still map, in every place: the port passes over
 * tiles eight at a time. */
static void
run_animateTiles_one(void)
{
    int i, x, y;

    state_start();
    for (x = 0; x < WORLD_X; x++)
        for (y = 0; y < WORLD_Y; y++)
            ref_Map[x][y] = (short)(y & 1 ? 0xf400 | 265 : 67);
    for (i = 0; i < WORLD_X * WORLD_Y; i += i < 200 || i > 11780 ? 1 : 37) {
        short *place = &ref_Map[i / WORLD_Y][i % WORLD_Y], was = *place;

        *place = 0x2800 | 63;
        cmp_sync();
        ref_animateTiles();
        animateTiles();
        cmp_check("place", i, 0);
        *place = was;
    }
}

static void
run_ClearCensus(void)
{
    short *counts[COUNTS];
    int k, i;

    counts[0] = &ref_PwrdZCnt;
    counts[1] = &ref_unPwrdZCnt;
    counts[2] = &ref_FirePop;
    counts[3] = &ref_RoadTotal;
    counts[4] = &ref_RailTotal;
    counts[5] = &ref_ResPop;
    counts[6] = &ref_ComPop;
    counts[7] = &ref_IndPop;
    counts[8] = &ref_ResZPop;
    counts[9] = &ref_ComZPop;
    counts[10] = &ref_IndZPop;
    counts[11] = &ref_HospPop;
    counts[12] = &ref_ChurchPop;
    counts[13] = &ref_PolicePop;
    counts[14] = &ref_FireStPop;
    counts[15] = &ref_StadiumPop;
    counts[16] = &ref_CoalPop;
    counts[17] = &ref_NuclearPop;
    counts[18] = &ref_PortPop;
    counts[19] = &ref_APortPop;
    state_start();
    for (k = 0; k < STATES; k++) {
        state_set(k);
        for (i = 0; i < COUNTS; i++)
            *counts[i] = (short)state_random(1, 30000);
        ref_PowerStackNum = state_random(1, 2000);
        cmp_sync();
        ref_ClearCensus();
        ClearCensus();
        cmp_check("state", k, 0);
    }
}

const CmpCase cases_frame[] = {
    { "animateTiles", run_animateTiles },
    { "animateTiles", run_animateTiles_all },
    { "animateTiles", run_animateTiles_one },
    { "ClearCensus", run_ClearCensus },
    { 0, 0 }
};
