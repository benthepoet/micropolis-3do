/* SPDX-License-Identifier: GPL-3.0-or-later */
/* s_zone.c, and RepairZone from s_sim.c. RZPop, CZPop, IZPop and DoFreePop
 * are in scan.c. DoZone waits for the special zones. */
#include "compare.h"
#include "state.h"

#define LOMASK 1023
#define ZONEBIT 1024

extern short ref_CChr, ref_CChr9, ref_NeedHosp, ref_NeedChurch;
extern short ref_RValve, ref_CValve, ref_IValve;
extern short *ref_PowerMap;
extern long ref_CityTime;

/* The kinds of zone: the tiles whose centres they use. */
typedef struct { short low, high; } Kind;
static const Kind RES = { 240, 408 }, HOSP = { 405, 422 };
static const Kind COM = { 423, 611 }, IND = { 612, 692 };
static const Kind ANY = { 0, 959 };

/* Zone centres, as each kind's growth leaves them. */
static int
centre(const Kind *kind)
{
    if (kind == &RES)
        return state_random(0, 2) ? 265 + 9 * state_random(0, 15) : 244;
    if (kind == &HOSP)
        return state_random(0, 1) ? 409 : 418;
    if (kind == &COM)
        return state_random(0, 3) ? 436 + 9 * state_random(0, 19) : 427;
    if (kind == &IND)
        return state_random(0, 3) ? 625 + 8 * state_random(0, 8) : 616;
    return state_random(kind->low, kind->high);
}

/* A zone of the map itself, if a search finds one. */
static int
find_zone(const Kind *kind)
{
    int i, at = state_random(0, WORLD_X * WORLD_Y - 1);

    for (i = 0; i < WORLD_X * WORLD_Y; i++) {
        int x = at / WORLD_Y, y = at % WORLD_Y;
        int tile = ref_Map[x][y] & LOMASK;

        if (ref_Map[x][y] & ZONEBIT && tile >= kind->low &&
            tile <= kind->high) {
            ref_SMapX = (short)x;
            ref_SMapY = (short)y;
            return 1;
        }
        at = (at + 1) % (WORLD_X * WORLD_Y);
    }
    return 0;
}

/* A zone put anywhere, often on an edge, with new surroundings: houses,
 * roads, clear land, parts of zones, and now and then fire. */
static void
put_zone(const Kind *kind)
{
    int dx, dy, how = state_random(0, 7);

    ref_SMapX = (short)state_random(0, WORLD_X - 1);
    ref_SMapY = (short)state_random(0, WORLD_Y - 1);
    if (how == 0)
        ref_SMapX = (short)(state_random(0, 1) ? 0 : WORLD_X - 1);
    if (how == 1)
        ref_SMapY = (short)(state_random(0, 1) ? 0 : WORLD_Y - 1);
    for (dx = -2; dx <= 2; dx++)
        for (dy = -2; dy <= 2; dy++) {
            int x = ref_SMapX + dx, y = ref_SMapY + dy, tile;

            if (x < 0 || x >= WORLD_X || y < 0 || y >= WORLD_Y)
                continue;
            switch (state_random(0, 5)) {
            case 0: tile = 0; break;
            case 1: tile = state_random(60, 210); break;
            case 2: tile = state_random(245, 264); break;
            case 3: tile = state_random(238, 250); break;
            case 4: tile = how == 7 ? state_random(44, 66) :
                    state_random(612, 692); break;
            default: tile = state_random(240, 248); break;
            }
            ref_Map[x][y] = (short)(tile | (state_random(0, 63) << 10 &
                                            ~ZONEBIT));
        }
    ref_Map[ref_SMapX][ref_SMapY] =
        (short)(centre(kind) | ZONEBIT | state_random(0, 63) << 10);
}

static void
next_zone(const Kind *kind, int i)
{
    if (!(i % 2) || !find_zone(kind))
        put_zone(kind);
    ref_CChr = ref_Map[ref_SMapX][ref_SMapY];
    ref_CChr9 = (short)(ref_CChr & LOMASK);
    ref_RValve = (short)state_random(-2000, 2000);
    ref_CValve = (short)state_random(-1500, 1500);
    ref_IValve = (short)state_random(-1500, 1500);
    ref_NeedHosp = (short)state_random(-1, 1);
    ref_NeedChurch = (short)state_random(-1, 1);
    ref_CityTime = state_random(0, 3) ? state_random(0, 99999) :
                   16L * state_random(0, 9999);
}

static void
next_state(int k)
{
    int i;

    state_set(k);
    for (i = 0; i < 850; i++)
        ref_PowerMap[i] = (short)(cmp_random() >> 16);
}

#define EACH \
    int k, i; \
    state_start(); \
    for (k = 0; k < STATES; k++) \
        for (next_state(k), i = 0; i < 120; i++)

/* p and v are the function's arguments, as `pset` and `vset` give them. */
#define RUN(name, kind, pset, vset, args) \
static void \
run_##name(void) \
{ \
    EACH { \
        int p, v; \
        next_zone(&kind, i); \
        p = pset; \
        v = vset; \
        cmp_sync(); \
        ref_##name args; \
        name args; \
        cmp_check("state, zone", k, i); \
        (void)p; \
        (void)v; \
    } \
}

#define RUN_RESULT(name, kind, pset, vset, args) \
static void \
run_##name(void) \
{ \
    EACH { \
        int p, v, a, b; \
        next_zone(&kind, i); \
        p = pset; \
        v = vset; \
        cmp_sync(); \
        a = ref_##name args; \
        b = name args; \
        cmp_result("state, zone", k, i, a, b); \
        cmp_check("state, zone", k, i); \
        (void)p; \
        (void)v; \
    } \
}

#define NOARGS(name) extern int ref_##name(void); extern void name(void);
#define ONEARG(name) extern int ref_##name(int); extern void name(int);
#define TWOARGS(name) \
    extern int ref_##name(int, int); extern void name(int, int);

NOARGS(DoHospChur) NOARGS(MakeHosp)
ONEARG(SetSmoke) ONEARG(DoIndustrial) ONEARG(DoCommercial)
ONEARG(DoResidential) ONEARG(IncROG) ONEARG(BuildHouse) ONEARG(ZonePlop)
TWOARGS(DoResIn) TWOARGS(DoComIn) TWOARGS(DoIndIn)
TWOARGS(DoResOut) TWOARGS(DoComOut) TWOARGS(DoIndOut)
TWOARGS(ResPlop) TWOARGS(ComPlop) TWOARGS(IndPlop)
extern int ref_GetCRVal(void), GetCRVal(void);
extern int ref_SetZPower(void), SetZPower(void);
extern int ref_EvalLot(int, int), EvalLot(int, int);
extern int ref_EvalRes(int), EvalRes(int);
extern int ref_EvalCom(int), EvalCom(int);
extern int ref_EvalInd(int), EvalInd(int);
extern int ref_RepairZone(short, short);
extern void RepairZone(short, short);

#define POWER state_random(0, 1)
#define VALUE state_random(0, 3)
#define TRAFFIC state_random(-1, 1)

RUN(DoHospChur, HOSP, 0, 0, ())
RUN(MakeHosp, RES, 0, 0, ())
RUN(SetSmoke, IND, POWER, 0, (p))
RUN(DoIndustrial, IND, POWER, 0, (p))
RUN(DoCommercial, COM, POWER, 0, (p))
RUN(DoResidential, RES, POWER, 0, (p))
RUN(IncROG, ANY, state_random(-8, 8), 0, (p))
RUN(BuildHouse, RES, VALUE, 0, (p))
RUN(ZonePlop, ANY, state_random(240, 760), 0, (p))
RUN(DoResIn, RES, state_random(0, 41), VALUE, (p, v))
RUN(DoComIn, COM, state_random(0, 6), VALUE, (p, v))
RUN(DoIndIn, IND, state_random(0, 5), state_random(0, 1), (p, v))
RUN(DoResOut, RES, i % 4 ? state_random(0, 18) : 8 * state_random(2, 5),
    VALUE, (p, v))
RUN(DoComOut, COM, state_random(0, 5), VALUE, (p, v))
RUN(DoIndOut, IND, state_random(0, 4), state_random(0, 1), (p, v))
RUN(ResPlop, RES, state_random(0, 3), VALUE, (p, v))
RUN(ComPlop, COM, state_random(0, 4), VALUE, (p, v))
RUN(IndPlop, IND, state_random(0, 3), state_random(0, 1), (p, v))
RUN(RepairZone, ANY, state_random(409, 816), state_random(3, 6),
    ((short)p, (short)v))
RUN_RESULT(GetCRVal, ANY, 0, 0, ())
RUN_RESULT(SetZPower, ANY, 0, 0, ())
RUN_RESULT(EvalLot, ANY, ref_SMapX, ref_SMapY, (p, v))
RUN_RESULT(EvalRes, RES, TRAFFIC, 0, (p))
RUN_RESULT(EvalCom, COM, TRAFFIC, 0, (p))
RUN_RESULT(EvalInd, IND, TRAFFIC, 0, (p))

/* The power plants, which are always powered. */
static void
run_SetZPower_plants(void)
{
    EACH {
        int a, b;

        next_zone(&ANY, 0);
        ref_CChr9 = (short)(i % 2 ? 750 : 816);
        cmp_sync();
        a = ref_SetZPower();
        b = SetZPower();
        cmp_result("state, plant", k, i, a, b);
        cmp_check("state, plant", k, i);
    }
}

/* Every land value against every pollution. */
static void
run_GetCRVal_all(void)
{
    int land, pollution;

    state_start();
    state_set(0);
    for (land = 0; land < 256; land++)
        for (pollution = 0; pollution < 256; pollution++) {
            ref_LandValueMem[ref_SMapX >> 1][ref_SMapY >> 1] =
                (unsigned char)land;
            ref_PollutionMem[ref_SMapX >> 1][ref_SMapY >> 1] =
                (unsigned char)pollution;
            cmp_sync();
            cmp_result("land value, pollution", land, pollution,
                       ref_GetCRVal(), GetCRVal());
            cmp_result("land value, pollution", land, pollution,
                       ref_EvalRes(1), EvalRes(1));
            cmp_check("land value, pollution", land, pollution);
        }
}

#define CASE(name) { #name, run_##name }

const CmpCase cases_zone[] = {
    CASE(DoHospChur), CASE(SetSmoke), CASE(DoIndustrial),
    CASE(DoCommercial), CASE(DoResidential), CASE(MakeHosp),
    CASE(GetCRVal), CASE(DoResIn), CASE(DoComIn), CASE(DoIndIn),
    CASE(IncROG), CASE(DoResOut), CASE(DoComOut), CASE(DoIndOut),
    CASE(BuildHouse), CASE(ResPlop), CASE(ComPlop), CASE(IndPlop),
    CASE(EvalLot), CASE(ZonePlop), CASE(EvalRes), CASE(EvalCom),
    CASE(EvalInd), CASE(SetZPower), CASE(RepairZone),
    { "SetZPower", run_SetZPower_plants },
    { "GetCRVal", run_GetCRVal_all },
    { 0, 0 }
};
