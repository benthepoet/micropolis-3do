/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The main loop: s_sim.c's SimFrame, Simulate, DoSimInit, InitSimMemory,
 * SimLoadInit, SetCommonInits, SetValves, TakeCensus and Take2Census; and
 * a whole frame with the screen's update: sim.c's sim_loop and sim_update,
 * w_tk.c's MicropolisTimerProc and DelayedUpdate. */
#include <stdio.h>
#include <string.h>
#include "compare.h"
#include "state.h"

#define HIST 240                /* shorts in each history */
#define MISCHISTLEN_SHORTS 120

extern short *ref_ResHis, *ref_ComHis, *ref_IndHis, *ref_MoneyHis;
extern short *ref_PollutionHis, *ref_CrimeHis, *ref_MiscHis;
extern short ref_ResHisMax, ref_ComHisMax, ref_IndHisMax;
extern short ref_Res2HisMax, ref_Com2HisMax, ref_Ind2HisMax;
extern short ref_Graph10Max, ref_Graph120Max, ref_AllMax, ref_NewGraph;
extern unsigned char *ref_History10[6], *ref_History120[6];
extern short ref_Scycle, ref_Fcycle, ref_Spdcycle, ref_DoInitialEval;
extern short ref_SimSpeed, ref_SimMetaSpeed, ref_InitSimLoad, ref_ScenarioID;
extern short ref_NoDisasters, ref_FloodCnt, ref_DisasterEvent;
extern short ref_DisasterWait, ref_ScoreType, ref_ScoreWait;
extern long ref_CityTime, ref_TotalFunds, ref_LastMesTime;
extern short ref_CityTax, ref_AvCityTax, ref_GameLevel, ref_CashFlow;
extern short ref_ResPop, ref_ComPop, ref_IndPop, ref_LastTotalPop;
extern short ref_HospPop, ref_ChurchPop, ref_NeedHosp, ref_NeedChurch;
extern short ref_CrimeAverage, ref_PolluteAverage, ref_LVAverage;
extern short ref_CrimeRamp, ref_PolluteRamp;
extern short ref_RValve, ref_CValve, ref_IValve, ref_ValveFlag;
extern short ref_ResCap, ref_ComCap, ref_IndCap;
extern short ref_CityClass, ref_CityScore, ref_TaxFlag;
extern float ref_EMarket;
extern long ref_TaxFund, ref_RoadFund, ref_PoliceFund, ref_FireFund;
extern long ref_RoadSpend, ref_PoliceSpend, ref_FireSpend;
extern float ref_roadPercent, ref_policePercent, ref_firePercent;
extern short ref_autoBudget, ref_MustUpdateOptions, ref_MustUpdateFunds;
extern short ref_StartingYear, ref_MessagePort, ref_MesNum;
extern short ref_HaveLastMessage, ref_autoGo, ref_UserSoundOn;
extern int ref_SoundInitialized;
extern int ref_sim_paused, ref_sim_paused_speed;
extern void *ref_sim_timer_token;
extern int ref_sim_timer_idle, ref_sim_timer_set, ref_UpdateDelayed;
extern int ref_tk_events__idle_count, cmp_idle_count;
extern long ref_tk_events__vclock_usec;
extern char *ref_ResourceDir;
extern char **ref_GetResource(char *, long);
extern char *StringData(long, long *);
extern void cmp_strings_forget(void);

#define NOARGS(name) extern int ref_##name(void); extern void name(void);
NOARGS(SimFrame) NOARGS(DoSimInit) NOARGS(InitSimMemory)
NOARGS(SimLoadInit) NOARGS(SetCommonInits) NOARGS(SetValves)
NOARGS(TakeCensus) NOARGS(Take2Census)
extern int ref_Simulate(int);
extern void Simulate(int);

/* The pictures the original's doAllGraphs fills: the graphs' own, which
 * initGraphs would allocate. The port leaves them to the platform
 * (DrawGraphs). */
static unsigned char pictures[12][120];

static char resdir[] = CITY_DIR "/../res";

/* Every case: the map, the pictures and the messages' file. */
static void
start(void)
{
    long size;
    int i;

    sim_start();
    for (i = 0; i < 6; i++) {
        ref_History10[i] = pictures[i];
        ref_History120[i] = pictures[6 + i];
    }
    cmp_strings_forget();
    ref_ResourceDir = resdir;
    cmp_sync();
    ref_GetResource("stri", 301);
    StringData(301, &size);
}

/* A value from a list of edges, or any from low to high. */
static long
pick(const long *edges, int n, long low, long high)
{
    return state_random(0, 1) ? edges[state_random(0, n - 1)] :
        state_random((int)low, (int)high);
}

static const long pops[] = {
    0, 1, 2, 7, 8, 9, 255, 256, 257, 4095, 32767, -1, -32768
};
#define POPS ((int)(sizeof pops / sizeof pops[0]))

/* The histories, as play leaves them or any. */
static void
history_state(void)
{
    short *h[6];
    int k, x, wide = state_random(0, 3) == 0;

    h[0] = ref_ResHis;
    h[1] = ref_ComHis;
    h[2] = ref_IndHis;
    h[3] = ref_MoneyHis;
    h[4] = ref_CrimeHis;
    h[5] = ref_PollutionHis;
    for (k = 0; k < 6; k++)
        for (x = 0; x < HIST; x++)
            h[k][x] = (short)(wide ? state_random(-32768, 32767) :
                              state_random(0, k < 3 ? 3000 : 255));
    for (x = 0; x < MISCHISTLEN_SHORTS; x++)
        ref_MiscHis[x] = (short)(wide ? state_random(-32768, 32767) :
                                 state_random(-2000, 2000));
    ref_ResHisMax = (short)state_random(0, 3000);
    ref_ComHisMax = (short)state_random(0, 3000);
    ref_IndHisMax = (short)state_random(0, 3000);
    ref_Res2HisMax = (short)state_random(0, 3000);
    ref_Com2HisMax = (short)state_random(0, 3000);
    ref_Ind2HisMax = (short)state_random(0, 3000);
}

/* The census and what SetValves reads besides the histories. */
static void
census_state(void)
{
    static const long valves[] = {
        -2000, -1999, -1500, -1499, 0, 1499, 1500, 1999, 2000, 2001, -2001
    };

    ref_ResPop = (short)pick(pops, POPS, 0, 30000);
    ref_ComPop = (short)pick(pops, POPS, 0, 6000);
    ref_IndPop = (short)pick(pops, POPS, 0, 6000);
    ref_HospPop = (short)state_random(0, 130);
    ref_ChurchPop = (short)state_random(0, 130);
    if (state_random(0, 1)) {           /* on the edges of ResPop >> 8 */
        ref_HospPop = (short)((ref_ResPop >> 8) + state_random(-1, 1));
        ref_ChurchPop = (short)((ref_ResPop >> 8) + state_random(-1, 1));
    }
    ref_TotalPop = (short)state_random(0, 9000);
    ref_LastTotalPop = (short)state_random(0, 9000);
    ref_CrimeAverage = (short)state_random(0, 255);
    ref_PolluteAverage = (short)state_random(0, 255);
    ref_LVAverage = (short)state_random(0, 255);
    ref_CrimeRamp = (short)state_random(-300, 300);
    ref_PolluteRamp = (short)state_random(-300, 300);
    ref_RValve = (short)pick(valves, 11, -2000, 2000);
    ref_CValve = (short)pick(valves, 11, -1500, 1500);
    ref_IValve = (short)pick(valves, 11, -1500, 1500);
    ref_ResCap = (short)state_random(0, 1);
    ref_ComCap = (short)state_random(0, 1);
    ref_IndCap = (short)state_random(0, 1);
    ref_EMarket = (float)(state_random(0, 3) ? state_random(0, 12) :
                          state_random(-100000, 100000) / 7.0);
    ref_CityTax = (short)state_random(0, 20);
    ref_GameLevel = (short)state_random(0, 2);
    ref_CityClass = (short)state_random(0, 5);
    ref_CityScore = (short)state_random(0, 1000);
    ref_CashFlow = (short)(state_random(0, 3) ? state_random(-3000, 3000) :
                           state_random(-32768, 32767));
}

/* The budget, the heads, the messages and the clock, as budget.c's. */
static void
other_state(void)
{
    ref_TaxFlag = (short)state_random(0, 1);
    ref_TaxFund = state_random(0, 100000);
    ref_TotalFunds = state_random(-1000, 1000000);
    ref_RoadFund = state_random(0, 30000);
    ref_PoliceFund = state_random(0, 30000);
    ref_FireFund = state_random(0, 30000);
    ref_RoadSpend = state_random(0, 30000);
    ref_PoliceSpend = state_random(0, 30000);
    ref_FireSpend = state_random(0, 30000);
    ref_roadPercent = ref_policePercent = ref_firePercent = 1.0f;
    ref_AvCityTax = (short)state_random(0, 2000);
    ref_autoBudget = (short)state_random(0, 1);
    ref_MustUpdateOptions = (short)state_random(0, 1);
    ref_MustUpdateFunds = (short)state_random(0, 1);
    ref_StartingYear = 1900;
    ref_MessagePort = (short)(state_random(0, 2) ? 0 : state_random(1, 60));
    ref_MesNum = 0;
    ref_LastMesTime = state_random(-2000, 2000);
    ref_HaveLastMessage = (short)state_random(0, 1);
    ref_autoGo = (short)state_random(0, 1);
    ref_UserSoundOn = (short)state_random(0, 1);
    ref_SoundInitialized = state_random(0, 1);
    ref_sim_paused = state_random(0, 1);
    ref_sim_paused_speed = state_random(0, 3);
    ref_SimMetaSpeed = (short)state_random(0, 3);
    /* No timer and an empty idle queue, on both sides. */
    ref_sim_timer_token = NULL;
    ref_sim_timer_idle = ref_sim_timer_set = 0;
    ref_UpdateDelayed = 0;
    ref_tk_events__idle_count = 0;
    cmp_idle_count = 0;
    ref_tk_events__vclock_usec = state_random(0, 999999);
    /* No disaster comes: DoDisasters has its own cases. */
    ref_NoDisasters = 1;
    ref_DisasterEvent = 0;
    ref_FloodCnt = (short)state_random(0, 3);
    ref_ScenarioID = 0;
    ref_ScoreType = 0;
}

/* doAllGraphs leaves AllMax at what the long histories give: the
 * original's state starts with that, so the platform's global ends as it
 * began. */
static void
graphs_state(void)
{
    short m = 0;

    if (ref_Res2HisMax > m) m = ref_Res2HisMax;
    if (ref_Com2HisMax > m) m = ref_Com2HisMax;
    if (ref_Ind2HisMax > m) m = ref_Ind2HisMax;
    ref_AllMax = m <= 128 ? 0 : m;
}

static void
all_state(void)
{
    history_state();
    census_state();
    other_state();
    graphs_state();
    ref_rand__next = cmp_random();
}

static void
run_SetValves(void)
{
    int i;

    start();
    for (i = 0; i < 20000; i++) {
        all_state();
        if (i % 4 == 0) {       /* employment near 1, the valves near edges */
            ref_ComHis[1] = (short)state_random(0, 400);
            ref_IndHis[1] = (short)state_random(0, 400);
            ref_ResPop = (short)(8 * (ref_ComHis[1] + ref_IndHis[1]) +
                                 state_random(-9, 9));
        }
        cmp_sync();
        ref_SetValves();
        SetValves();
        cmp_check("try", i, 0);
    }
}

/* The valve a population gives, as SetValves works it out (docs/FLOATS.md),
 * or with one step done the other way. how: 0 as SetValves, 1 the birth
 * rate in float, 2 migration in double. Where two answers differ, the
 * precision of that step shows in a valve. */
static int
res_valve(int n, int jobs, int how)
{
    float nf = (float)n, e, migration, births, projected, r;

    e = (float)((float)jobs / nf);
    migration = how == 2 ? (float)((double)nf * (e - 1.0)) :
        (float)(nf * (float)(e - 1));
    births = how == 1 ? (float)(nf * (float).02) :
        (float)((double)nf * .02);
    projected = (float)((float)(nf + migration) + births);
    r = (float)(projected / nf);
    if (r > 2)
        r = 2;
    r = (float)((float)(r - 1) * 600);
    return (int)r;
}

/* As res_valve, for the commercial valve: the internal market divided in
 * double, as SetValves does, or in float. */
static int
com_valve(int n, int com, float labor, int float_market)
{
    float market, r;

    market = float_market ? (float)((float)(n + com) / (float)3.7) :
        (float)((double)(float)(n + com) / 3.7);
    r = (float)((float)(market * labor) / (float)com);
    if (r > 2)
        r = 2;
    r = (float)((float)(r - 1) * 600);
    return (int)r;
}

/* The populations where the precision of the birth rate, of migration or
 * of the market's division changes a valve: none of the random states
 * reach them. */
static void
run_SetValves_precision(void)
{
    int n, jobs, com, l, found = 0;

    start();
    for (n = 1; n < 4096; n++)
        for (jobs = 0; jobs <= 6000; jobs++)
            if (res_valve(n, jobs, 0) != res_valve(n, jobs, 1) ||
                res_valve(n, jobs, 0) != res_valve(n, jobs, 2)) {
                all_state();
                ref_ResPop = (short)(8 * n);
                ref_ComHis[1] = (short)jobs;
                ref_IndHis[1] = 0;
                ref_RValve = 0;
                ref_ResCap = 0;
                ref_CityTax = 7;
                ref_GameLevel = 0;
                cmp_sync();
                ref_SetValves();
                SetValves();
                cmp_check("residents: n, jobs", n, jobs);
                found++;
            }
    for (l = 0; l < 2; l++)
        for (com = 1; com <= 6000; com++)
            for (n = 0; n < 4096; n++)
                if (com_valve(n, com, l ? (float)1.3 : 1, 0) !=
                    com_valve(n, com, l ? (float)1.3 : 1, 1)) {
                    all_state();
                    ref_ResPop = (short)(8 * n);
                    ref_ComPop = (short)com;
                    ref_IndPop = 0;
                    /* LaborBase 1 with no jobs, or 1.3 with twice as many
                     * workers as jobs. */
                    ref_ComHis[1] = (short)l;
                    ref_IndHis[1] = 0;
                    ref_ResHis[1] = (short)(2 * l);
                    ref_CValve = 0;
                    ref_ComCap = 0;
                    ref_CityTax = 7;
                    ref_GameLevel = 0;
                    cmp_sync();
                    ref_SetValves();
                    SetValves();
                    cmp_check("market: n, com", n, com);
                    found++;
                }
    cmp_result("populations found", 0, 0, found > 0, 1);
}

#define RUN(name, count) \
static void \
run_##name(void) \
{ \
    int i; \
    start(); \
    for (i = 0; i < (count); i++) { \
        all_state(); \
        cmp_sync(); \
        ref_##name(); \
        name(); \
        cmp_check("try", i, 0); \
    } \
}

RUN(TakeCensus, 6000)
RUN(Take2Census, 3000)
RUN(SetCommonInits, 200)

/* Each city: what the file's MiscHis gives, with the edges of its
 * checks, and every scenario number. */
static void
run_SimLoadInit(void)
{
    int k, i;

    start();
    for (k = 0; k < STATES; k++) {
        state_set(k);
        for (i = 0; i < 4; i++) {
            all_state();
            ref_MiscHis[1] = (short)(i == 0 ? 0 : state_random(-5, 12));
            ref_MiscHis[15] = (short)state_random(-1, 3);
            ref_MiscHis[16] = (short)state_random(-1, 6);
            ref_MiscHis[17] = (short)(i == 1 ? state_random(-1, 2) :
                                      i == 2 ? state_random(998, 1001) :
                                      state_random(0, 1000));
            ref_CityTime = i == 3 ? -state_random(1, 100) :
                state_random(0, 100000);
            ref_ScenarioID = (short)state_random(-1, 10);
            ref_InitSimLoad = 1;
            cmp_sync();
            ref_SimLoadInit();
            SimLoadInit();
            cmp_check("state, try", k, i);
        }
    }
}

static void
run_InitSimMemory(void)
{
    int k;

    start();
    for (k = 0; k < CITIES; k++) {
        state_set(k);
        all_state();
        ref_InitSimLoad = 2;
        cmp_sync();
        ref_InitSimMemory();
        InitSimMemory();
        cmp_check("state", k, 0);
    }
}

/* A new city, a loaded one, and neither. The bundled cities only: the
 * random maps have buildings too near the edge, where the original's scan
 * draws off the map (BUG-010); mapscan.c's cases cover them. */
static void
run_DoSimInit(void)
{
    int k, i;

    start();
    for (k = 0; k < CITIES; k++)
        for (i = 0; i < 4; i++) {
            state_set(k);
            all_state();
            ref_InitSimLoad = (short)i;
            ref_ScenarioID = (short)(i == 1 ? state_random(0, 8) : 0);
            if (ref_ScenarioID)
                ref_InitSimLoad = 1;
            cmp_sync();
            ref_DoSimInit();
            DoSimInit();
            cmp_check("state, InitSimLoad", k, i);
        }
}

/* Every step of the timetable, at every speed, with the counters and the
 * city time near the edges each step tests. The bundled cities, as for
 * DoSimInit. */
static void
run_Simulate(void)
{
    int k, step, i;

    start();
    for (k = 0; k < CITIES; k++)
        for (step = 0; step < 16; step++)
            for (i = 0; i < 4; i++) {
                int t = state_random(0, 2000);

                state_set(k);
                all_state();
                ref_SimSpeed = (short)state_random(0, 4);
                ref_Scycle = (short)(state_random(0, 1) ?
                                     1023 - state_random(0, 1) :
                                     state_random(0, 1023));
                if (state_random(0, 1))         /* on a multiple of 5..20 */
                    ref_Scycle = (short)(state_random(1, 20) *
                                         state_random(0, 50) % 1024);
                ref_CityTime = state_random(0, 1) ? 48L * t :
                    state_random(0, 1) ? 4L * t : t;
                ref_DoInitialEval = (short)state_random(0, 1);
                cmp_sync();
                ref_Simulate(step);
                Simulate(step);
                cmp_check("state, step", k, step);
            }
}

/* The speeds and the counters at their wraps. */
static void
run_SimFrame(void)
{
    int i;

    start();
    for (i = 0; i < 4000; i++) {
        if (i % 200 == 0)
            state_set(i / 200 % CITIES);
        all_state();
        ref_SimSpeed = (short)state_random(0, 3);
        ref_Spdcycle = (short)(state_random(0, 1) ? 1023 - state_random(0, 2) :
                               state_random(0, 1023));
        ref_Fcycle = (short)(state_random(0, 1) ? 1023 - state_random(0, 1) :
                             state_random(0, 1023));
        ref_Scycle = (short)state_random(0, 1023);
        ref_CityTime = state_random(0, 100000);
        cmp_sync();
        ref_SimFrame();
        SimFrame();
        cmp_check("try", i, 0);
    }
}

/* A whole city run frame after frame, as play does: one state for each
 * bundled city, 16 * 48 frames, a year of city time. */
static void
run_Simulate_year(void)
{
    int k, f;

    start();
    for (k = 0; k < CITIES; k += 3) {
        state_set(k);
        all_state();
        ref_SimSpeed = 3;
        ref_Fcycle = 0;
        ref_Scycle = 0;
        ref_CityTime = 48L * state_random(0, 100) + 40;
        cmp_sync();
        for (f = 1; f <= 16 * 48; f++) {
            ref_Simulate(f & 15);
            Simulate(f & 15);
            if (f % 16 == 15) {
                cmp_check("city, frame", k, f);
                cmp_sync();
            }
        }
    }
}

/* The screen's update after anything, and whole frames, with two editors
 * and two maps, or fewer (screen.c). */
extern int cmp_draws;
extern int ref_sim_loop(int);
extern void sim_loop(int), sim_update(void), MicropolisTimerProc(void);
extern void DelayedUpdate(void), ref_sim_update(void);
extern void ref_MicropolisTimerProc(void *), ref_DelayedUpdate(void *);
extern short ref_ShakeNow, ref_CensusChanged, ref_EvalChanged;
extern int ref_sim_skips, ref_sim_skip, ref_NeedRest, ref_PendingTool;
extern int ref_sim_loops, ref_MustDrawCurrPercents, ref_heat_steps;
extern int ref_MustDrawBudgetWindow;
extern Sprite *ref_NewSprite(char *, int, int, int);
extern Sprite *NewSprite(char *, int, int, int);

static void
frame_start(void)
{
    int i;

    start();
    screen_start();
    for (i = 0; i < SPRITES; i++) {
        ref_made[i] = ref_NewSprite("", i % TYPES + 1, 0, 0);
        made[i] = NewSprite("", i % TYPES + 1, 0, 0);
    }
}

static void
frame_state(int k)
{
    state_set(k);
    all_state();
    world_random(1);
    screen_views();
    ref_SimSpeed = (short)state_random(0, 3);
    ref_ShakeNow = (short)(state_random(0, 2) ? 0 : state_random(1, 3));
    ref_NeedRest = state_random(0, 3);
    ref_sim_skips = state_random(0, 1) ? 0 : state_random(1, 4);
    ref_sim_skip = state_random(0, 1) ? 0 : state_random(1, 4);
    ref_sim_loops = state_random(0, 100000);
    ref_CensusChanged = (short)state_random(0, 1);
    ref_NewGraph = (short)state_random(0, 1);
    ref_EvalChanged = (short)state_random(0, 1);
    ref_MustDrawCurrPercents = state_random(0, 1);
    ref_MustDrawBudgetWindow = state_random(0, 1);
    ref_PendingTool = -1;
    ref_heat_steps = 0;         /* the port has no heat branch */
    ref_Fcycle = (short)state_random(0, 1023);
    ref_Scycle = (short)state_random(0, 1023);
    ref_CityTime = state_random(0, 100000);
}

/* The original's call in a, the port's in b: then the views, the jobs
 * they queued and every global. AllMax is the graphs' own (doAllGraphs). */
#define FRAME(i, j, a, b) \
    do { \
        short allmax = ref_AllMax; \
        cmp_sync(); \
        screen_attach(2 - (i) % 7 / 5, 2 - (i) % 5 / 3); \
        cmp_draws = 0;          /* a frame's drawing starts */ \
        a; \
        b; \
        screen_detach(); \
        ref_AllMax = allmax; \
        screen_same(i, j); \
        screen_idle("idle jobs", i, j); \
        cmp_check("try, frame", i, j); \
    } while (0)

/* The clock at each edge of the flag's blink. */
static void
run_sim_update(void)
{
    static const long times[] = { 0, 1, 499999, 500000, 500001, 999999 };
    int i;

    frame_start();
    for (i = 0; i < 1500; i++) {
        frame_state(i % CITIES);
        ref_tk_events__vclock_usec = i % 2 ? times[i / 2 % 6] :
            state_random(0, 999999);
        ref_heat_steps = state_random(0, 3) == 0;
        FRAME(i, 0, ref_sim_update(), sim_update());
    }
}

static void
run_DelayedUpdate(void)
{
    int i;

    frame_start();
    for (i = 0; i < 300; i++) {
        frame_state(i % CITIES);
        ref_UpdateDelayed = state_random(0, 1);
        FRAME(i, 0, ref_DelayedUpdate(0), DelayedUpdate());
    }
}

/* Single frames from anywhere, then runs of them, in which the views'
 * skips, the shaking and the animation carry over. */
static void
run_sim_loop(void)
{
    int i, j;

    frame_start();
    for (i = 0; i < 300; i++) {
        frame_state(i % CITIES);
        FRAME(i, 0, ref_sim_loop(i % 4 != 0), sim_loop(i % 4 != 0));
    }
    for (i = 0; i < CITIES; i++) {
        frame_state(i);
        ref_SimSpeed = 3;
        for (j = 0; j < 40; j++) {
            ref_tk_events__vclock_usec = j * 25000L % 1000000L;
            if (j == 20)
                ref_ShakeNow = (short)(i % 3);
            FRAME(i, j, ref_sim_loop(1), sim_loop(1));
        }
    }
}

/* The timer's own state too: it is running, and may be waiting to start. */
static void
run_MicropolisTimerProc(void)
{
    int i;

    frame_start();
    for (i = 0; i < 300; i++) {
        frame_state(i % CITIES);
        ref_sim_timer_set = 1;
        ref_sim_timer_token = 0;
        ref_sim_timer_idle = i % 3 == 0;
        FRAME(i, 0, ref_MicropolisTimerProc(0), MicropolisTimerProc());
    }
}

const CmpCase cases_loop[] = {
    { "sim_loop", run_sim_loop },
    { "sim_update", run_sim_update },
    { "MicropolisTimerProc", run_MicropolisTimerProc },
    { "DelayedUpdate", run_DelayedUpdate },
    { "SimFrame", run_SimFrame },
    { "Simulate", run_Simulate },
    { "Simulate", run_Simulate_year },
    { "DoSimInit", run_DoSimInit },
    { "InitSimMemory", run_InitSimMemory },
    { "SimLoadInit", run_SimLoadInit },
    { "SetCommonInits", run_SetCommonInits },
    { "SetValves", run_SetValves },
    { "SetValves", run_SetValves_precision },
    { "TakeCensus", run_TakeCensus },
    { "Take2Census", run_Take2Census },
    { 0, 0 }
};
