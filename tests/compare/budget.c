/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The budget: w_budget.c, and s_sim.c's CollectTax and UpdateFundEffects. */
#include <stdio.h>
#include <string.h>
#include "compare.h"
#include "state.h"

extern float ref_roadPercent, ref_policePercent, ref_firePercent;
extern long ref_roadValue, ref_policeValue, ref_fireValue;
extern long ref_roadMaxValue, ref_policeMaxValue, ref_fireMaxValue;
extern int ref_MustDrawCurrPercents, ref_MustDrawBudgetWindow;
extern long ref_RoadFund, ref_PoliceFund, ref_FireFund, ref_TaxFund;
extern long ref_RoadSpend, ref_PoliceSpend, ref_FireSpend, ref_TotalFunds;
extern long ref_CityTime, ref_LastCityTime, ref_LastCityYear;
extern long ref_LastCityMonth, ref_LastFunds, ref_LastR, ref_LastC, ref_LastI;
extern long ref_LastMesTime;
extern short ref_RoadEffect, ref_PoliceEffect, ref_FireEffect;
extern short ref_CityTax, ref_TaxFlag, ref_AvCityTax, ref_CashFlow;
extern short ref_PolicePop, ref_FireStPop, ref_RoadTotal, ref_RailTotal;
extern short ref_GameLevel, ref_LVAverage;
extern short ref_autoBudget, ref_MustUpdateOptions, ref_MustUpdateFunds;
extern short ref_ValveFlag, ref_StartingYear;
extern short ref_MessagePort, ref_MesNum, ref_MesX, ref_MesY;
extern short ref_HaveLastMessage, ref_autoGo, ref_UserSoundOn;
extern int ref_SoundInitialized;
extern int ref_sim_paused, ref_sim_paused_speed;
extern short ref_SimMetaSpeed, ref_SimSpeed;
extern void *ref_sim_timer_token;
extern int ref_sim_timer_idle, ref_sim_timer_set, ref_UpdateDelayed;
extern int ref_tk_events__idle_count, cmp_idle_count;
extern char *ref_ResourceDir;
extern long ref_tk_events__vclock_usec;

extern char **ref_GetResource(char *, long);
extern char *StringData(long, long *);
extern void cmp_strings_forget(void);

#define NOARGS(name) extern int ref_##name(void); extern void name(void);
NOARGS(InitFundingLevel) NOARGS(DoBudget) NOARGS(DoBudgetFromMenu)
NOARGS(drawBudgetWindow) NOARGS(ReallyDrawBudgetWindow)
NOARGS(drawCurrPercents) NOARGS(ReallyDrawCurrPercents)
NOARGS(UpdateBudgetWindow) NOARGS(UpdateBudget)
NOARGS(ShowBudgetWindowAndStartWaiting) NOARGS(CollectTax)
NOARGS(UpdateFundEffects)
extern int ref_DoBudgetNow(int);
extern void DoBudgetNow(int);
extern int ref_SetBudget(char *, char *, char *, char *, short);
extern void SetBudget(char *, char *, char *, char *, short);
extern int ref_SetBudgetValues(char *, char *, char *, char *, char *,
                               char *);
extern void SetBudgetValues(char *, char *, char *, char *, char *, char *);

static char resdir[] = CITY_DIR "/../res";

/* DoBudgetNow runs DoUpdateHeads, whose doMessage may read stri.301: both
 * sides read it first (tests/harness/compare/README.md). */
static void
load_strings(void)
{
    long size;

    state_start();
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

/* A percentage as the setters store it (n / 100.0), or 0, 1 or any. */
static float
percent(void)
{
    int k = state_random(0, 5);

    if (k < 3)
        return (float)(state_random(0, 100) / 100.0);
    if (k == 3)
        return state_random(0, 1) ? 1.0f : 0.0f;
    return (float)(state_random(0, 1000000) / 1000000.0);
}

static const long funds[] = {
    0, 1, 2, 99, 100, 101, 3000, 32767, 32768, 65535, 65536, 100000,
    16777216, 16777217
};
#define FUNDS ((int)(sizeof funds / sizeof funds[0]))

static void
fund_state(void)
{
    ref_FireFund = pick(funds, FUNDS, 0, 60000);
    ref_PoliceFund = pick(funds, FUNDS, 0, 60000);
    ref_RoadFund = pick(funds, FUNDS, 0, 60000);
    ref_TaxFund = pick(funds, FUNDS, 0, 200000);
    ref_firePercent = percent();
    ref_policePercent = percent();
    ref_roadPercent = percent();
}

/* Total funds that put TaxFund + TotalFunds on or beside the edges of
 * DoBudgetNow: the road, road and fire, and all three requests. */
static void
money_state(void)
{
    long f = (int)((float)ref_FireFund * ref_firePercent);
    long p = (int)((float)ref_PoliceFund * ref_policePercent);
    long r = (int)((float)ref_RoadFund * ref_roadPercent);
    long edges[4];
    int k = state_random(0, 4);

    edges[0] = 0;
    edges[1] = r;
    edges[2] = r + f;
    edges[3] = r + f + p;
    if (k < 4)
        ref_TotalFunds = edges[k] + state_random(-1, 1) - ref_TaxFund;
    else
        ref_TotalFunds = state_random(-100000, 1000000);
}

/* The rest of what the budget reaches: the heads, messages, pause. */
static void
other_state(void)
{
    ref_autoBudget = (short)state_random(0, 1);
    ref_MustUpdateOptions = (short)state_random(0, 1);
    ref_MustUpdateFunds = (short)state_random(0, 1);
    ref_ValveFlag = (short)state_random(0, 1);
    ref_CityTax = (short)state_random(0, 20);
    ref_StartingYear = 1900;
    ref_CityTime = state_random(0, 48 * 100);
    ref_LastCityTime = ref_LastCityYear = ref_LastCityMonth = -999999;
    ref_LastFunds = ref_LastR = ref_LastC = ref_LastI = -999999;
    ref_MessagePort = (short)(state_random(0, 2) ? 0 : state_random(1, 60));
    ref_MesNum = (short)(state_random(0, 1) * state_random(-60, 60));
    ref_MesX = ref_MesY = 0;
    ref_LastMesTime = state_random(-2000, 2000);
    ref_HaveLastMessage = (short)state_random(0, 1);
    ref_autoGo = (short)state_random(0, 1);
    ref_UserSoundOn = (short)state_random(0, 1);
    ref_SoundInitialized = state_random(0, 1);
    ref_tk_events__vclock_usec = state_random(0, 999999);
    ref_sim_paused = state_random(0, 1);
    ref_sim_paused_speed = state_random(0, 3);
    ref_SimMetaSpeed = (short)state_random(0, 3);
    ref_SimSpeed = (short)state_random(0, 3);
    /* No timer and an empty idle queue, on both sides. */
    ref_sim_timer_token = NULL;
    ref_sim_timer_idle = ref_sim_timer_set = 0;
    ref_UpdateDelayed = 0;
    ref_tk_events__idle_count = 0;
    cmp_idle_count = 0;
    ref_MustDrawCurrPercents = state_random(0, 1);
    ref_MustDrawBudgetWindow = state_random(0, 1);
}

/* What was last given out, near and far from the funds. */
static void
value_state(void)
{
    static const long v[] = {
        0, 1, 32767, 32768, -32768, 65535, 65536, 100000, -1
    };

    ref_fireValue = pick(v, 9, 0, 60000);
    ref_policeValue = pick(v, 9, 0, 60000);
    ref_roadValue = pick(v, 9, 0, 60000);
    ref_fireMaxValue = pick(funds, FUNDS, 0, 60000);
    ref_policeMaxValue = pick(funds, FUNDS, 0, 60000);
    ref_roadMaxValue = pick(funds, FUNDS, 0, 60000);
    ref_FireSpend = pick(v, 9, 0, 60000);
    ref_PoliceSpend = pick(v, 9, 0, 60000);
    ref_RoadSpend = pick(v, 9, 0, 60000);
}

static void
all_state(void)
{
    fund_state();
    money_state();
    other_state();
    value_state();
    if (state_random(0, 3) == 0)        /* the flow far beyond a short */
        ref_TaxFund = ref_fireValue + ref_policeValue + ref_roadValue +
            pick(funds, FUNDS, -70000, 70000) * (state_random(0, 1) ? 1 : -1);
}

#define EACH(count) \
    int i; \
    load_strings(); \
    for (i = 0; i < (count); i++)

#define RUN(name, count) \
static void \
run_##name(void) \
{ \
    EACH(count) { \
        all_state(); \
        cmp_sync(); \
        ref_##name(); \
        name(); \
        cmp_check("try", i, 0); \
    } \
    ref_tk_events__vclock_usec = 0; \
}

RUN(InitFundingLevel, 200)
RUN(DoBudget, 6000)
RUN(DoBudgetFromMenu, 3000)
RUN(drawBudgetWindow, 100)
RUN(ReallyDrawBudgetWindow, 6000)
RUN(drawCurrPercents, 100)
RUN(ReallyDrawCurrPercents, 6000)
RUN(UpdateBudgetWindow, 3000)
RUN(UpdateBudget, 1000)
RUN(ShowBudgetWindowAndStartWaiting, 2000)

static void
run_DoBudgetNow(void)
{
    EACH(8000) {
        int fromMenu = state_random(0, 3) ? i & 1 : state_random(-2, 2);

        all_state();
        cmp_sync();
        ref_DoBudgetNow(fromMenu);
        DoBudgetNow(fromMenu);
        cmp_check("try, fromMenu", i, fromMenu);
    }
    ref_tk_events__vclock_usec = 0;
}

/* The census as the tax sees it: populations, roads, land value, tax
 * rate and game level, with the tax port open or shut. */
static void
tax_state(void)
{
    static const long pops[] = { 0, 1, 2, 119, 120, 121, 32767, -1 };

    all_state();
    ref_TaxFlag = (short)(state_random(0, 3) == 0);
    ref_AvCityTax = (short)state_random(-2000, 2000);
    ref_PolicePop = (short)pick(pops, 8, 0, 300);
    ref_FireStPop = (short)pick(pops, 8, 0, 300);
    ref_RoadTotal = (short)pick(pops, 8, 0, 30000);
    ref_RailTotal = (short)pick(pops, 8, 0, 16000);
    ref_TotalPop = (short)pick(pops, 8, 0, 32767);
    ref_LVAverage = (short)pick(pops, 8, 0, 255);
    ref_GameLevel = (short)state_random(0, 2);
    ref_CashFlow = (short)state_random(-100, 100);
}

static void
run_CollectTax(void)
{
    EACH(8000) {
        tax_state();
        cmp_sync();
        ref_CollectTax();
        CollectTax();
        cmp_check("try", i, 0);
    }
    ref_tk_events__vclock_usec = 0;
}

/* Spending under, at and over each fund, and funds of 0. */
static void
run_UpdateFundEffects(void)
{
    EACH(6000) {
        all_state();
        if (state_random(0, 1)) {
            ref_RoadSpend = ref_RoadFund + state_random(-2, 2);
            ref_PoliceSpend = ref_PoliceFund + state_random(-2, 2);
            ref_FireSpend = ref_FireFund + state_random(-2, 2);
        }
        cmp_sync();
        ref_UpdateFundEffects();
        UpdateFundEffects();
        cmp_check("try", i, 0);
    }
    /* Every fund up to 2000, with any spending up to it: the ratios where
     * the double multiply truncates below the float one. */
    for (i = 1; i <= 2000; i++) {
        all_state();
        ref_RoadFund = ref_PoliceFund = ref_FireFund = i;
        ref_RoadSpend = state_random(0, i);
        ref_PoliceSpend = state_random(0, i);
        ref_FireSpend = state_random(0, i);
        cmp_sync();
        ref_UpdateFundEffects();
        UpdateFundEffects();
        cmp_check("fund", i, 0);
    }
}

static void
run_SetBudget(void)
{
    static const char *const texts[] = { "", "+$0", "-$1,234", "a {b} c" };
    char a[4][32], b[4][32];

    EACH(64) {
        short tax = (short)state_random(-3, 25);
        int k;

        for (k = 0; k < 4; k++) {
            strcpy(a[k], texts[(i >> k) & 3]);
            strcpy(b[k], a[k]);
        }
        cmp_sync();
        ref_SetBudget(a[0], a[1], a[2], a[3], tax);
        SetBudget(b[0], b[1], b[2], b[3], tax);
        cmp_check("try, tax", i, tax);
    }
}

static void
run_SetBudgetValues(void)
{
    char a[6][32], b[6][32];

    EACH(3000) {
        int k;

        fund_state();
        for (k = 0; k < 6; k++) {
            sprintf(a[k], "$%d", state_random(0, 100000));
            strcpy(b[k], a[k]);
        }
        cmp_sync();
        ref_SetBudgetValues(a[0], a[1], a[2], a[3], a[4], a[5]);
        SetBudgetValues(b[0], b[1], b[2], b[3], b[4], b[5]);
        cmp_check("try", i, 0);
    }
}

const CmpCase cases_budget[] = {
    { "InitFundingLevel", run_InitFundingLevel },
    { "DoBudget", run_DoBudget },
    { "DoBudgetFromMenu", run_DoBudgetFromMenu },
    { "DoBudgetNow", run_DoBudgetNow },
    { "drawBudgetWindow", run_drawBudgetWindow },
    { "ReallyDrawBudgetWindow", run_ReallyDrawBudgetWindow },
    { "drawCurrPercents", run_drawCurrPercents },
    { "ReallyDrawCurrPercents", run_ReallyDrawCurrPercents },
    { "UpdateBudgetWindow", run_UpdateBudgetWindow },
    { "UpdateBudget", run_UpdateBudget },
    { "ShowBudgetWindowAndStartWaiting",
      run_ShowBudgetWindowAndStartWaiting },
    { "SetBudget", run_SetBudget },
    { "SetBudgetValues", run_SetBudgetValues },
    { "CollectTax", run_CollectTax },
    { "UpdateFundEffects", run_UpdateFundEffects },
    { 0, 0 }
};
