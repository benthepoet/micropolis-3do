/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The evaluation: s_eval.c, w_eval.c and w_update.c's UpdateEvaluation. */
#include <stdio.h>
#include <string.h>
#include "compare.h"
#include "state.h"

extern short ref_EvalValid, ref_CityYes, ref_CityNo;
extern short ref_ProblemTable[10], ref_ProblemTaken[10];
extern short ref_ProblemVotes[10], ref_ProblemOrder[4];
extern long ref_CityPop, ref_deltaCityPop, ref_CityAssValue;
extern short ref_CityClass, ref_CityScore, ref_deltaCityScore;
extern short ref_AverageCityScore, ref_TrafficAverage;
extern short ref_EvalChanged, ref_GameLevel, ref_StartingYear;
extern long ref_CityTime;
extern short ref_ResPop, ref_ComPop, ref_IndPop;
extern short ref_RoadTotal, ref_RailTotal, ref_PolicePop, ref_FireStPop;
extern short ref_HospPop, ref_StadiumPop, ref_PortPop, ref_APortPop;
extern short ref_CoalPop, ref_NuclearPop, ref_FirePop;
extern short ref_CrimeAverage, ref_PolluteAverage, ref_LVAverage;
extern short ref_CityTax;
extern short ref_ResCap, ref_ComCap, ref_IndCap;
extern short ref_RoadEffect, ref_PoliceEffect, ref_FireEffect;
extern short ref_RValve, ref_CValve, ref_IValve;
extern short ref_PwrdZCnt, ref_unPwrdZCnt;

#define NOARGS(name) extern int ref_##name(void); extern void name(void);
NOARGS(CityEvaluation) NOARGS(EvalInit) NOARGS(GetAssValue)
NOARGS(DoPopNum) NOARGS(DoProblems) NOARGS(VoteProblems)
NOARGS(GetScore) NOARGS(DoVotes) NOARGS(doScoreCard) NOARGS(ChangeEval)
NOARGS(scoreDoer) NOARGS(UpdateEvaluation)
#define RESULT(name) extern int ref_##name(void), name(void);
RESULT(AverageTrf) RESULT(GetUnemployment) RESULT(GetFire)
extern int ref_SetEvaluation(char *, char *, char *, char *, char *, char *,
                             char *, char *, char *, char *, char *, char *,
                             char *, char *, char *, char *, char *, char *);
extern void SetEvaluation(char *, char *, char *, char *, char *, char *,
                          char *, char *, char *, char *, char *, char *,
                          char *, char *, char *, char *, char *, char *);

/* A value from a list of edges, or any from low to high. */
static long
pick(const long *edges, int n, long low, long high)
{
    return state_random(0, 1) ? edges[state_random(0, n - 1)] :
        state_random((int)low, (int)high);
}

static const long pops[] = {
    0, 1, 2, 99, 100, 101, 2000, 4095, 4096, 32767, -1, -32768
};
#define POPS ((int)(sizeof pops / sizeof pops[0]))

/* City populations on and beside the class edges, and the start's -1. */
static const long citypops[] = {
    -1, 0, 1, 2000, 2001, 10000, 10001, 50000, 50001, 100000, 100001,
    500000, 500001, 6553400, -20
};
#define CITYPOPS ((int)(sizeof citypops / sizeof citypops[0]))

/* The problems, their votes and order, as play leaves them or any. */
static void
problem_state(void)
{
    int k, wide = state_random(0, 3) == 0;

    for (k = 0; k < 10; k++) {
        ref_ProblemTable[k] = (short)(wide ? state_random(-400, 700) :
            k < 7 ? state_random(0, 300) : 0);
        ref_ProblemTaken[k] = (short)state_random(0, 1);
        ref_ProblemVotes[k] = (short)(k < 7 || wide ?
            state_random(0, 1) * state_random(0, 100) : 0);
    }
    for (k = 0; k < 4; k++)
        ref_ProblemOrder[k] = (short)state_random(0, 7);
}

/* The census and effects the score reads. */
static void
census_state(void)
{
    static const long effects[] = { 0, 1, 31, 32, 33, 999, 1000, 1001 };
    static const long valves[] = { -1500, -1001, -1000, -999, 0, 1500 };
    short *pop[10];
    int k;

    pop[0] = &ref_RoadTotal;
    pop[1] = &ref_RailTotal;
    pop[2] = &ref_PolicePop;
    pop[3] = &ref_FireStPop;
    pop[4] = &ref_HospPop;
    pop[5] = &ref_StadiumPop;
    pop[6] = &ref_PortPop;
    pop[7] = &ref_APortPop;
    pop[8] = &ref_CoalPop;
    pop[9] = &ref_NuclearPop;
    for (k = 0; k < 10; k++)
        *pop[k] = (short)pick(pops, POPS, 0, 300);
    ref_ResPop = (short)pick(pops, POPS, 0, 32767);
    ref_ComPop = (short)pick(pops, POPS, 0, 4000);
    ref_IndPop = (short)pick(pops, POPS, 0, 4000);
    ref_FirePop = (short)pick(pops, POPS, 0, 80);
    ref_CrimeAverage = (short)pick(pops, POPS, 0, 255);
    ref_PolluteAverage = (short)pick(pops, POPS, 0, 255);
    ref_LVAverage = (short)pick(pops, POPS, 0, 255);
    ref_CityTax = (short)state_random(0, 20);
    ref_ResCap = (short)state_random(0, 1);
    ref_ComCap = (short)state_random(0, 1);
    ref_IndCap = (short)state_random(0, 1);
    ref_RoadEffect = (short)pick(effects, 8, 0, 32);
    ref_PoliceEffect = (short)pick(effects, 8, 0, 1000);
    ref_FireEffect = (short)pick(effects, 8, 0, 1000);
    ref_RValve = (short)pick(valves, 6, -1500, 1500);
    ref_CValve = (short)pick(valves, 6, -1500, 1500);
    ref_IValve = (short)pick(valves, 6, -1500, 1500);
    ref_PwrdZCnt = (short)pick(pops, POPS, 0, 500);
    ref_unPwrdZCnt = (short)pick(pops, POPS, 0, 500);
}

/* The evaluation's own globals, the date and the level. */
static void
eval_state(void)
{
    ref_EvalValid = (short)state_random(0, 1);
    ref_CityYes = (short)state_random(0, 100);
    ref_CityNo = (short)(100 - ref_CityYes);
    ref_CityPop = pick(citypops, CITYPOPS, 0, 800000);
    switch (state_random(0, 4)) {       /* the branches of GetScore's SM */
    case 0: ref_deltaCityPop = 0; break;
    case 1: ref_deltaCityPop = ref_CityPop; break;
    case 2: ref_deltaCityPop = state_random(1, 20000); break;
    case 3: ref_deltaCityPop = -state_random(1, 20000); break;
    default: ref_deltaCityPop = pick(citypops, CITYPOPS, -800000, 800000);
    }
    ref_CityAssValue = state_random(0, 0x7fffffff);
    ref_CityClass = (short)state_random(0, 5);
    ref_CityScore = (short)(state_random(0, 7) ? state_random(0, 1000) :
                            state_random(-32768, 32767));
    ref_deltaCityScore = (short)state_random(-1000, 1000);
    ref_AverageCityScore = (short)state_random(0, 1000);
    ref_TrafficAverage = (short)state_random(0, 600);
    ref_EvalChanged = (short)state_random(0, 1);
    ref_GameLevel = (short)state_random(0, 2);
    ref_StartingYear = 1900;
    ref_CityTime = state_random(0, 48 * 1000);
    ref_TotalPop = (short)(state_random(0, 3) ? pick(pops, POPS, 0, 9000) :
                           0);
}

static void
all_state(void)
{
    problem_state();
    census_state();
    eval_state();
    ref_rand__next = cmp_random();
}

#define RUN(name, count) \
static void \
run_##name(void) \
{ \
    int i; \
    state_start(); \
    for (i = 0; i < (count); i++) { \
        all_state(); \
        cmp_sync(); \
        ref_##name(); \
        name(); \
        cmp_check("try", i, 0); \
    } \
}

RUN(EvalInit, 200)
RUN(GetAssValue, 4000)
/* Populations that put CityPop on and beside each class edge. */
static void
run_DoPopNum(void)
{
    static const long edges[] = { 100, 500, 2500, 5000, 25000 };
    int i;

    state_start();
    for (i = 0; i < 6000; i++) {
        all_state();
        if (i & 1) {
            ref_ComPop = (short)state_random(0, 200);
            ref_IndPop = (short)state_random(0, 200);
            ref_ResPop = (short)(edges[state_random(0, 4)] +
                                 state_random(-1, 1) -
                                 8 * (ref_ComPop + ref_IndPop));
        }
        cmp_sync();
        ref_DoPopNum();
        DoPopNum();
        cmp_check("try", i, 0);
    }
}
RUN(VoteProblems, 8000)
RUN(GetScore, 20000)
RUN(DoVotes, 4000)
RUN(doScoreCard, 6000)
RUN(ChangeEval, 100)
RUN(scoreDoer, 3000)
RUN(UpdateEvaluation, 100)

/* Every FirePop: some wrap the short to just over 255. */
static void
run_GetFire(void)
{
    long f;
    int r, p;

    state_start();
    for (f = -32768; f <= 32767; f++) {
        all_state();
        ref_FirePop = (short)f;
        cmp_sync();
        r = ref_GetFire();
        p = GetFire();
        cmp_result("FirePop", f, 0, r, p);
        cmp_check("FirePop", f, 0);
    }
}

/* Every population that play reaches for the ratio, and the shifts that
 * wrap a short. */
static void
run_GetUnemployment(void)
{
    int i, r, p;

    state_start();
    for (i = 0; i < 20000; i++) {
        all_state();
        if (i & 1) {
            ref_ResPop = (short)state_random(-32768, 32767);
            ref_ComPop = (short)state_random(-32768, 32767);
            ref_IndPop = (short)state_random(-32768, 32767);
        }
        cmp_sync();
        r = ref_GetUnemployment();
        p = GetUnemployment();
        cmp_result("try", i, 0, r, p);
        cmp_check("try", i, 0);
    }
}

/* The overlays as each state leaves them. */
static void
run_AverageTrf(void)
{
    int i, r, p;

    state_start();
    for (i = 0; i < 3 * STATES; i++) {
        state_set(i % STATES);
        all_state();
        cmp_sync();
        r = ref_AverageTrf();
        p = AverageTrf();
        cmp_result("state", i % STATES, 0, r, p);
        cmp_check("state", i % STATES, 0);
    }
}

/* Every average: all land valued, every traffic cell the same. */
static void
run_AverageTrf_each(void)
{
    int v, x, y, r, p;

    state_start();
    for (v = 0; v < 256; v++) {
        all_state();
        for (x = 0; x < HWLDX; x++)
            for (y = 0; y < HWLDY; y++) {
                ref_LandValueMem[x][y] = 1;
                ref_TrfDensity[x][y] = (unsigned char)v;
            }
        cmp_sync();
        r = ref_AverageTrf();
        p = AverageTrf();
        cmp_result("value", v, 0, r, p);
        cmp_check("value", v, 0);
    }
}

/* DoProblems and the whole evaluation, on the overlays too. */
static void
run_DoProblems(void)
{
    int i;

    state_start();
    for (i = 0; i < 4 * STATES; i++) {
        state_set(i % STATES);
        all_state();
        cmp_sync();
        ref_DoProblems();
        DoProblems();
        cmp_check("try", i, 0);
    }
}

static void
run_CityEvaluation(void)
{
    int i;

    state_start();
    for (i = 0; i < 4 * STATES; i++) {
        state_set(i % STATES);
        all_state();
        cmp_sync();
        ref_CityEvaluation();
        CityEvaluation();
        cmp_check("try", i, 0);
    }
}

/* Twice in a row: the second VoteProblems reads the ProblemTaken[0] the
 * first DoProblems left (BUG-001). */
static void
run_CityEvaluation_twice(void)
{
    int i;

    state_start();
    for (i = 0; i < 2 * STATES; i++) {
        state_set(i % STATES);
        all_state();
        if (ref_TotalPop == 0)
            ref_TotalPop = 1;
        cmp_sync();
        ref_CityEvaluation();
        CityEvaluation();
        cmp_check("first", i, 0);
        cmp_sync();
        ref_CityEvaluation();
        CityEvaluation();
        cmp_check("second", i, 0);
    }
}

static void
run_SetEvaluation(void)
{
    static const char *const texts[] = { "", " ", "12%", "a {b} c" };
    char a[18][32], b[18][32];
    int i, k;

    state_start();
    for (i = 0; i < 256; i++) {
        for (k = 0; k < 18; k++) {
            strcpy(a[k], texts[state_random(0, 3)]);
            strcpy(b[k], a[k]);
        }
        cmp_sync();
        ref_SetEvaluation(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7],
                          a[8], a[9], a[10], a[11], a[12], a[13], a[14],
                          a[15], a[16], a[17]);
        SetEvaluation(b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7], b[8],
                      b[9], b[10], b[11], b[12], b[13], b[14], b[15], b[16],
                      b[17]);
        cmp_check("try", i, 0);
    }
}

const CmpCase cases_eval[] = {
    { "CityEvaluation", run_CityEvaluation },
    { "CityEvaluation", run_CityEvaluation_twice },
    { "EvalInit", run_EvalInit },
    { "GetAssValue", run_GetAssValue },
    { "DoPopNum", run_DoPopNum },
    { "DoProblems", run_DoProblems },
    { "VoteProblems", run_VoteProblems },
    { "AverageTrf", run_AverageTrf },
    { "AverageTrf", run_AverageTrf_each },
    { "GetUnemployment", run_GetUnemployment },
    { "GetFire", run_GetFire },
    { "GetScore", run_GetScore },
    { "DoVotes", run_DoVotes },
    { "doScoreCard", run_doScoreCard },
    { "ChangeEval", run_ChangeEval },
    { "scoreDoer", run_scoreDoer },
    { "SetEvaluation", run_SetEvaluation },
    { "UpdateEvaluation", run_UpdateEvaluation },
    { 0, 0 }
};
