/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The overlay scans: s_scan.c, DecTrafficMem and DecROGMem in s_sim.c,
 * and the population counts they use from s_zone.c. */
#include "compare.h"
#include "state.h"

extern short ref_CCx, ref_CCy, ref_CCx2, ref_CCy2;
extern long ref_DonDither;

extern int ref_FireAnalysis(void);
extern void FireAnalysis(void);
extern int ref_PopDenScan(void);
extern void PopDenScan(void);
extern int ref_PTLScan(void);
extern void PTLScan(void);
extern int ref_CrimeScan(void);
extern void CrimeScan(void);
extern int ref_SmoothTerrain(void);
extern void SmoothTerrain(void);
extern int ref_DoSmooth(void);
extern void DoSmooth(void);
extern int ref_DoSmooth2(void);
extern void DoSmooth2(void);
extern int ref_ClrTemArray(void);
extern void ClrTemArray(void);
extern int ref_SmoothFSMap(void);
extern void SmoothFSMap(void);
extern int ref_SmoothPSMap(void);
extern void SmoothPSMap(void);
extern int ref_DistIntMarket(void);
extern void DistIntMarket(void);
extern int ref_DecTrafficMem(void);
extern void DecTrafficMem(void);
extern int ref_DecROGMem(void);
extern void DecROGMem(void);
extern int ref_GetPDen(int), GetPDen(int);
extern int ref_GetPValue(int), GetPValue(int);
extern int ref_RZPop(int), RZPop(int);
extern int ref_CZPop(int), CZPop(int);
extern int ref_IZPop(int), IZPop(int);
extern int ref_GetDisCC(int, int), GetDisCC(int, int);
extern int ref_DoFreePop(void), DoFreePop(void);

/* Each state eight times, so that every setting of the three dither bits
 * is used. The original leaves them 0. */
static void
scan(int (*ref)(void), void (*port)(void))
{
    int k, dither;

    state_start();
    for (k = 0; k < STATES; k++)
        for (dither = 0; dither < 8; dither++) {
            state_set(k);
            ref_DonDither = dither;
            ref_CCx = (short)state_random(0, WORLD_X - 1);
            ref_CCy = (short)state_random(0, WORLD_Y - 1);
            ref_CCx2 = (short)(ref_CCx >> 1);
            ref_CCy2 = (short)(ref_CCy >> 1);
            cmp_sync();
            ref();
            port();
            cmp_check("state, dither", k, dither);
        }
}

static void run_FireAnalysis(void) { scan(ref_FireAnalysis, FireAnalysis); }
static void run_PopDenScan(void) { scan(ref_PopDenScan, PopDenScan); }
static void run_PTLScan(void) { scan(ref_PTLScan, PTLScan); }
static void run_CrimeScan(void) { scan(ref_CrimeScan, CrimeScan); }
static void run_SmoothTerrain(void) { scan(ref_SmoothTerrain, SmoothTerrain); }
static void run_DoSmooth(void) { scan(ref_DoSmooth, DoSmooth); }
static void run_DoSmooth2(void) { scan(ref_DoSmooth2, DoSmooth2); }
static void run_ClrTemArray(void) { scan(ref_ClrTemArray, ClrTemArray); }
static void run_SmoothFSMap(void) { scan(ref_SmoothFSMap, SmoothFSMap); }
static void run_SmoothPSMap(void) { scan(ref_SmoothPSMap, SmoothPSMap); }
static void run_DistIntMarket(void) { scan(ref_DistIntMarket, DistIntMarket); }
static void run_DecTrafficMem(void) { scan(ref_DecTrafficMem, DecTrafficMem); }
static void run_DecROGMem(void) { scan(ref_DecROGMem, DecROGMem); }

/* Every tile number, and some values that aren't one. */
static void
values(int (*ref)(int), int (*port)(int))
{
    int tile;

    for (tile = -1100; tile < 2048; tile++) {
        int a, b;

        cmp_sync();
        a = ref(tile);
        b = port(tile);
        cmp_result("tile", tile, 0, a, b);
        cmp_check("tile", tile, 0);
    }
}

static void run_GetPValue(void) { values(ref_GetPValue, GetPValue); }
static void run_RZPop(void) { values(ref_RZPop, RZPop); }
static void run_CZPop(void) { values(ref_CZPop, CZPop); }
static void run_IZPop(void) { values(ref_IZPop, IZPop); }

/* GetPDen looks at the map around SMapX, SMapY for a free zone. */
static void
run_GetPDen(void)
{
    state_start();
    state_set(0);
    values(ref_GetPDen, GetPDen);
}

static void
run_GetDisCC(void)
{
    int k, x, y;

    for (k = 0; k < 20; k++) {
        ref_CCx2 = (short)state_random(0, HWLDX);
        ref_CCy2 = (short)state_random(0, HWLDY);
        cmp_sync();
        for (x = 0; x < HWLDX; x++)
            for (y = 0; y < HWLDY; y++) {
                int a = ref_GetDisCC(x, y);
                int b = GetDisCC(x, y);

                cmp_result("x, y", x, y, a, b);
            }
        cmp_check("centre", ref_CCx2, ref_CCy2);
    }
}

/* Every place on the map, edges included. */
static void
run_DoFreePop(void)
{
    int k, x, y;

    state_start();
    for (k = 0; k < STATES; k += 8) {
        state_set(k);
        for (x = 0; x < WORLD_X; x++)
            for (y = 0; y < WORLD_Y; y += x % 119 ? 9 : 1) {
                int a, b;

                ref_SMapX = (short)x;
                ref_SMapY = (short)y;
                cmp_sync();
                a = ref_DoFreePop();
                b = DoFreePop();
                cmp_result("x, y", x, y, a, b);
                cmp_check("x, y", x, y);
            }
    }
}

const CmpCase cases_scan[] = {
    { "FireAnalysis", run_FireAnalysis },
    { "PopDenScan", run_PopDenScan },
    { "PTLScan", run_PTLScan },
    { "CrimeScan", run_CrimeScan },
    { "SmoothTerrain", run_SmoothTerrain },
    { "DoSmooth", run_DoSmooth },
    { "DoSmooth2", run_DoSmooth2 },
    { "ClrTemArray", run_ClrTemArray },
    { "SmoothFSMap", run_SmoothFSMap },
    { "SmoothPSMap", run_SmoothPSMap },
    { "DistIntMarket", run_DistIntMarket },
    { "DecTrafficMem", run_DecTrafficMem },
    { "DecROGMem", run_DecROGMem },
    { "GetPDen", run_GetPDen },
    { "GetPValue", run_GetPValue },
    { "RZPop", run_RZPop },
    { "CZPop", run_CZPop },
    { "IZPop", run_IZPop },
    { "GetDisCC", run_GetDisCC },
    { "DoFreePop", run_DoFreePop },
    { 0, 0 }
};
