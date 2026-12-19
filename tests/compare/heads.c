/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What the simulation keeps for the display: w_update.c's date, demand and
 * options; w_util.c's SetYear and DoPopUpMessage; w_graph.c's
 * ChangeCensus. */
#include <stdio.h>
#include <string.h>
#include "compare.h"
#include "state.h"

extern long ref_CityTime, ref_TotalFunds;
extern long ref_LastCityTime, ref_LastCityYear, ref_LastCityMonth;
extern long ref_LastFunds, ref_LastR, ref_LastC, ref_LastI, ref_LastMesTime;
extern short ref_StartingYear, ref_MustUpdateFunds, ref_MustUpdateOptions;
extern short ref_ValveFlag, ref_RValve, ref_CValve, ref_IValve;
extern short ref_autoBudget, ref_autoGo, ref_autoBulldoze, ref_NoDisasters;
extern short ref_UserSoundOn, ref_MessagePort, ref_MesNum, ref_MesX;
extern short ref_MesY, ref_LastPicNum, ref_HaveLastMessage;
extern short ref_CensusChanged;
extern int ref_DoAnimation, ref_DoMessages, ref_DoNotices;
extern int ref_SoundInitialized;
extern char *ref_ResourceDir;
extern long ref_tk_events__vclock_sec, ref_tk_events__vclock_usec;

extern char **ref_GetResource(char *, long);
extern char *StringData(long, long *);
extern void cmp_strings_forget(void);

#define NOARGS(name) extern int ref_##name(void); extern void name(void);
NOARGS(DoUpdateHeads) NOARGS(UpdateGraphs) NOARGS(UpdateHeads)
NOARGS(doTimeStuff) NOARGS(updateDate) NOARGS(showValves) NOARGS(drawValve)
NOARGS(updateOptions) NOARGS(ChangeCensus)
extern int ref_SetDemand(double, double, double);
extern void SetDemand(double, double, double);
extern int ref_UpdateOptionsMenu(int);
extern void UpdateOptionsMenu(int);
extern int ref_SetYear(int);
extern void SetYear(int);
extern int ref_DoPopUpMessage(char *);
extern void DoPopUpMessage(char *);

static char resdir[] = CITY_DIR "/../res";

/* updateDate runs doMessage, which may read stri.301: both sides read it
 * first (tests/harness/compare/README.md). */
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

/* A value from a list of edges, or any. */
static long
pick(const long *edges, int n, long low, long high)
{
    return state_random(0, 1) ? edges[state_random(0, n - 1)] :
        state_random((int)low, (int)high);
}

/* The date: city times in the first years, up to and past the year
 * 1,000,000 that sends the date back, and any. */
static void
date_state(void)
{
    static const long years[] = {
        1900, 1950, 2000, 0, -1, 32767, -32768
    };
    int k = state_random(0, 2);

    ref_StartingYear = (short)pick(years, 7, -2000, 3000);
    if (k == 0)
        ref_CityTime = state_random(0, 48 * 300);
    else if (k == 1)            /* the last months before the wrap */
        ref_CityTime = 48L * (1000000L - ref_StartingYear) +
            state_random(-60, 60);
    else    /* never negative: the month would index before dateStr */
        ref_CityTime = (long)cmp_random() & 0x7fffffffL;
    ref_LastCityTime = state_random(-5, 5);
    ref_LastCityYear = state_random(0, 1) ?
        ref_CityTime / 48 + ref_StartingYear : state_random(-999999, 3000);
    ref_LastCityMonth = state_random(-1, 12);
    /* A quiet message state, or a message to show. */
    ref_MessagePort = (short)(state_random(0, 2) ? 0 : state_random(-45, 60));
    ref_MesNum = (short)(state_random(0, 1) * state_random(-60, 60));
    ref_MesX = ref_MesY = 0;
    ref_LastPicNum = (short)state_random(-45, -9);
    ref_LastMesTime = state_random(-2000, 2000);
    ref_HaveLastMessage = (short)state_random(0, 1);
    ref_autoGo = (short)state_random(0, 1);
    ref_UserSoundOn = (short)state_random(0, 1);
    ref_SoundInitialized = state_random(0, 1);
    ref_tk_events__vclock_usec = state_random(0, 999999);
    ref_rand__next = cmp_random();
}

/* The valves around the clamp, and what was shown last. */
static void
valve_state(void)
{
    static const long v[] = {
        -1501, -1500, -1499, -150, -100, -99, -1, 0, 1, 99, 100, 150, 1499,
        1500, 1501, -32768, 32767
    };

    ref_RValve = (short)pick(v, 17, -2000, 2000);
    ref_CValve = (short)pick(v, 17, -2000, 2000);
    ref_IValve = (short)pick(v, 17, -2000, 2000);
    ref_LastR = state_random(0, 1) ? ref_RValve : pick(v, 17, -2000, 2000);
    ref_LastC = state_random(0, 1) ? ref_CValve : pick(v, 17, -2000, 2000);
    ref_LastI = state_random(0, 1) ? ref_IValve : pick(v, 17, -2000, 2000);
    ref_ValveFlag = (short)state_random(0, 1);
}

static void
option_state(void)
{
    ref_MustUpdateOptions = (short)state_random(0, 1);
    ref_autoBudget = (short)state_random(0, 1);
    ref_autoGo = (short)state_random(0, 1);
    ref_autoBulldoze = (short)state_random(0, 1);
    ref_NoDisasters = (short)state_random(0, 1);
    ref_UserSoundOn = (short)state_random(0, 1);
    ref_DoAnimation = state_random(0, 1);
    ref_DoMessages = state_random(0, 1);
    ref_DoNotices = state_random(0, 1);
    /* Values other than 0 and 1, as the settings may hold. */
    if (state_random(0, 3) == 0)
        ref_autoBudget = (short)state_random(-2, 2);
    if (state_random(0, 3) == 0)
        ref_DoMessages = state_random(-2, 2);
}

static void
all_state(void)
{
    date_state();
    valve_state();
    option_state();
    ref_MustUpdateFunds = (short)state_random(0, 1);
    ref_TotalFunds = state_random(-1000, 100000);
    ref_LastFunds = state_random(0, 1) ? ref_TotalFunds : 20000;
    ref_CensusChanged = (short)state_random(0, 1);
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

RUN(DoUpdateHeads, 3000)
RUN(UpdateHeads, 3000)
RUN(doTimeStuff, 3000)
RUN(updateDate, 6000)
RUN(showValves, 3000)
RUN(drawValve, 6000)
RUN(updateOptions, 3000)
RUN(UpdateGraphs, 20)
RUN(ChangeCensus, 20)

/* Demands with fractions, on and off the hundreds, both signs. */
static void
run_SetDemand(void)
{
    static const double d[] = {
        0.0, -0.0, 99.0, 100.0, 100.5, -99.0, -100.0, -100.5, 1500.0,
        -1500.0, 149.99, -149.99, 1e-9, -1e-9
    };
    EACH(3000) {
        double r = state_random(0, 1) ? d[state_random(0, 13)] :
            state_random(-200000, 200000) / 100.0;
        double c = d[i % 14];
        double v = state_random(-1500, 1500) + state_random(0, 99) / 100.0;

        cmp_sync();
        ref_SetDemand(r, c, v);
        SetDemand(r, c, v);
        cmp_check("try", i, 0);
    }
}

/* Every set of the eight options, and the bits above them. */
static void
run_UpdateOptionsMenu(void)
{
    EACH(512) {
        int options = i < 256 ? i : (int)cmp_random();

        cmp_sync();
        ref_UpdateOptionsMenu(options);
        UpdateOptionsMenu(options);
        cmp_check("options", options, i);
    }
}

/* Years before, at and after the start, from any time. */
static void
run_SetYear(void)
{
    EACH(4000) {
        int year;

        all_state();
        ref_CityTime = state_random(0, 48 * 400);
        ref_StartingYear = (short)state_random(1800, 2100);
        year = state_random(0, 1) ? ref_StartingYear + state_random(-3, 3) :
            state_random(-5000, 999990);
        cmp_sync();
        ref_SetYear(year);
        SetYear(year);
        cmp_check("try, year", i, year);
    }
}

static void
run_DoPopUpMessage(void)
{
    static const char *const texts[] = { "", "Hello", "a {b} c" };
    char a[32], b[32];

    EACH(3) {
        strcpy(a, texts[i]);
        strcpy(b, texts[i]);
        cmp_sync();
        ref_DoPopUpMessage(a);
        DoPopUpMessage(b);
        cmp_check("text", i, 0);
    }
}

const CmpCase cases_heads[] = {
    { "DoUpdateHeads", run_DoUpdateHeads },
    { "UpdateGraphs", run_UpdateGraphs },
    { "UpdateHeads", run_UpdateHeads },
    { "doTimeStuff", run_doTimeStuff },
    { "updateDate", run_updateDate },
    { "showValves", run_showValves },
    { "drawValve", run_drawValve },
    { "SetDemand", run_SetDemand },
    { "updateOptions", run_updateOptions },
    { "UpdateOptionsMenu", run_UpdateOptionsMenu },
    { "SetYear", run_SetYear },
    { "DoPopUpMessage", run_DoPopUpMessage },
    { "ChangeCensus", run_ChangeCensus },
    { 0, 0 }
};
