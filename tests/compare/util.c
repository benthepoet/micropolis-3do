/* SPDX-License-Identifier: GPL-3.0-or-later */
/* w_util.c's money text, pause, speed, game level and city name; w_tk.c's
 * timer and Kick; Spend, SetFunds and TickCount (w_stubs.c); UpdateFunds
 * and ReallyUpdateFunds (w_update.c). */
#include <stdio.h>
#include <string.h>
#include "compare.h"
#include "state.h"

#define CLOCK_START_TIMER 1
#define CLOCK_DELAYED_UPDATE 2

extern int ref_sim_paused, ref_sim_paused_speed, ref_sim_skips, ref_sim_skip;
extern short ref_SimMetaSpeed, ref_SimSpeed, ref_GameLevel;
extern short ref_MustUpdateFunds;
extern long ref_TotalFunds, ref_LastFunds, ref_CityTime;
extern short ref_StartingYear;
extern char *ref_CityName;
extern void *ref_sim_timer_token;
extern int ref_sim_timer_idle, ref_sim_timer_set, ref_UpdateDelayed;
extern char *CityName;

/* The reference's virtual clock, idle queue and timers
 * (ref/patches/headless/tk_events.c). */
extern long ref_tk_events__vclock_sec, ref_tk_events__vclock_usec;
typedef struct { void (*proc)(void *); void *data; } RefIdle;
extern RefIdle ref_tk_events__idles[];
extern int ref_tk_events__idle_count;
extern void *ref_Tk_CreateTimerHandler(int, void (*)(void *), void *);


/* The stand-ins' side (seams.c). */
extern int cmp_idle[], cmp_idle_count, cmp_cancelled;

extern int ref_makeDollarDecimalStr(char *, char *);
extern void makeDollarDecimalStr(char *, char *);
extern int ref_Pause(void), ref_Resume(void), ref_setSpeed(short);
extern void Pause(void), Resume(void), setSpeed(short);
extern int ref_setSkips(int);
extern void setSkips(int);
extern int ref_SetGameLevelFunds(short), ref_SetGameLevel(short);
extern void SetGameLevelFunds(short), SetGameLevel(short);
extern int ref_UpdateGameLevel(void);
extern void UpdateGameLevel(void);
extern int ref_setCityName(char *), ref_setAnyCityName(char *);
extern void setCityName(char *), setAnyCityName(char *);
extern int ref_CurrentYear(void), CurrentYear(void);
extern int ref_StartMicropolisTimer(void), ref_StopMicropolisTimer(void);
extern void StartMicropolisTimer(void), StopMicropolisTimer(void);
extern int ref_Kick(void);
extern void Kick(void);
extern int ref_Spend(int), ref_SetFunds(int);
extern void Spend(int), SetFunds(int);
extern long ref_TickCount(void), TickCount(void);
extern int ref_UpdateFunds(void), ref_ReallyUpdateFunds(void);
extern void UpdateFunds(void), ReallyUpdateFunds(void);

/* Money, as play and the cases give it. */
static long
amount(void)
{
    static const long edges[] = {
        0, 1, -1, 9, 10, 99, 100, 999, 1000, -999, -1000, 9999, 99999,
        100000, 999999, 1000000, -382, -99999, 2147483647L,
        -2147483647L - 1
    };
    int k = state_random(0, 9);

    if (k < 4)
        return edges[state_random(0, sizeof edges / sizeof edges[0] - 1)];
    if (k < 8)
        return state_random(-1000000, 1000000);
    return (long)cmp_random();
}

/* The same text from both, byte for byte up to its end. */
static void
same_text(const char *what, long a, const char *ref, const char *port)
{
    int i;

    for (i = 0; ref[i] && i < 255; i++)
        cmp_result(what, a, i, ref[i], port[i]);
    cmp_result(what, a, i, ref[i], port[i]);
}

static void
run_makeDollarDecimalStr(void)
{
    char num[32], ref[64], port[64];
    int i;

    for (i = 0; i < 4000; i++) {
        long n = amount();

        if (i < 2000)
            sprintf(num, "%ld", n);
        else    /* digits only, of every length up to 12 */
            sprintf(num, "%.*lu", i % 12 + 1,
                    (unsigned long)cmp_random() % 1000000000UL);
        memset(ref, 0x55, sizeof ref);
        memset(port, 0x55, sizeof port);
        cmp_sync();
        ref_makeDollarDecimalStr(num, ref);
        makeDollarDecimalStr(num, port);
        same_text("number", i, ref, port);
        cmp_check("number", i, 0);
    }
}

/* The original's two jobs as its queue holds them. A case's own use of
 * their names goes through the engine's call counter, so timer_case takes
 * the addresses from the queue. */
static void (*start_timer)(void *), (*delayed_update)(void *);

/* The idle queues are the same jobs in the same order. */
static void
same_idle(const char *what, long a)
{
    int i;

    cmp_result(what, a, -1, ref_tk_events__idle_count, cmp_idle_count);
    for (i = 0; i < ref_tk_events__idle_count && i < cmp_idle_count; i++) {
        void (*p)(void *) = ref_tk_events__idles[i].proc;
        int job = p == start_timer ? CLOCK_START_TIMER :
            p == delayed_update ? CLOCK_DELAYED_UPDATE : -1;

        cmp_result(what, a, i, job, cmp_idle[i]);
    }
}

static void
never(void *data)
{
    (void)data;
}

/* Pause, speed and the timer as play leaves them, or past their limits.
 * A set timer is a real one of the reference's, so that cancelling it
 * works there. */
static void
timer_state(void)
{
    int k = state_random(0, 3);

    ref_sim_paused = state_random(0, 1);
    ref_sim_paused_speed = state_random(-1, 4);
    ref_SimMetaSpeed = (short)state_random(-1, 4);
    ref_SimSpeed = (short)state_random(0, 3);
    ref_sim_timer_idle = k & 1;
    ref_sim_timer_set = k >> 1;
    ref_sim_timer_token = NULL;
    if (ref_sim_timer_set && state_random(0, 3))
        ref_sim_timer_token = ref_Tk_CreateTimerHandler(50, never, NULL);
    ref_UpdateDelayed = state_random(0, 1);
    ref_tk_events__idle_count = 0;
    cmp_idle_count = 0;
    if (ref_sim_timer_idle) {
        /* The job that a set sim_timer_idle stands for, and another. */
        ref_tk_events__idles[0].proc = start_timer;
        ref_tk_events__idles[0].data = NULL;
        ref_tk_events__idles[1].proc = delayed_update;
        ref_tk_events__idles[1].data = NULL;
        ref_tk_events__idle_count = 2;
        cmp_idle[0] = CLOCK_START_TIMER;
        cmp_idle[1] = CLOCK_DELAYED_UPDATE;
        cmp_idle_count = 2;
    }
}

/* Each timer state, then the call, then whether the reference's timer was
 * cancelled exactly when the port's was. */
static void
timer_case(int which)
{
    int i;

    state_start();
    /* First a Kick from an empty queue, which also gives DelayedUpdate,
     * then a start of the timer, which gives its job. */
    ref_UpdateDelayed = 0;
    ref_tk_events__idle_count = 0;
    cmp_idle_count = 0;
    cmp_sync();
    ref_Kick();
    Kick();
    delayed_update = ref_tk_events__idles[0].proc;
    cmp_result("first Kick", which, 0, ref_tk_events__idle_count, 1);
    same_idle("first Kick", which);
    cmp_check("first Kick", which, 0);
    ref_sim_timer_idle = 0;
    ref_tk_events__idle_count = 0;
    cmp_idle_count = 0;
    cmp_sync();
    ref_StartMicropolisTimer();
    StartMicropolisTimer();
    start_timer = ref_tk_events__idles[0].proc;
    cmp_result("first start", which, 0, start_timer != delayed_update, 1);
    same_idle("first start", which);
    cmp_check("first start", which, 0);
    for (i = 0; i < 2000; i++) {
        short speed = (short)state_random(-2, 5);
        int *timer;

        timer_state();
        timer = (int *)ref_sim_timer_token;
        cmp_cancelled = 0;
        cmp_sync();
        switch (which) {
        case 0: ref_Pause(); Pause(); break;
        case 1: ref_Resume(); Resume(); break;
        case 2: ref_setSpeed(speed); setSpeed(speed); break;
        case 3: ref_StartMicropolisTimer(); StartMicropolisTimer(); break;
        case 4: ref_StopMicropolisTimer(); StopMicropolisTimer(); break;
        default: ref_Kick(); Kick(); break;
        }
        cmp_result("cancelled", i, speed,
                   timer && !*timer ? (long)timer : 0L, cmp_cancelled);
        same_idle("idle", i);
        if (timer)              /* free its place in the reference's table */
            *timer = 0;
        cmp_check("timer", i, speed);
    }
}

static void run_Pause(void) { timer_case(0); }
static void run_Resume(void) { timer_case(1); }
static void run_setSpeed(void) { timer_case(2); }
static void run_StartMicropolisTimer(void) { timer_case(3); }
static void run_StopMicropolisTimer(void) { timer_case(4); }
static void run_Kick(void) { timer_case(5); }

static void
run_setSkips(void)
{
    int i;

    for (i = 0; i < 100; i++) {
        int skips = state_random(-5, 100);

        ref_sim_skip = state_random(-5, 100);
        cmp_sync();
        ref_setSkips(skips);
        setSkips(skips);
        cmp_check("skips", i, skips);
    }
}

/* Funds as play leaves them, and whether they still have to be shown. */
static void
funds_state(void)
{
    ref_TotalFunds = amount();
    ref_LastFunds = state_random(0, 3) ? amount() : ref_TotalFunds;
    ref_MustUpdateFunds = (short)state_random(0, 1);
}

static void
level_case(int which)
{
    int i;

    for (i = 0; i < 200; i++) {
        short level = (short)state_random(-2, 4);

        funds_state();
        ref_GameLevel = (short)state_random(0, 2);
        cmp_sync();
        switch (which) {
        case 0: ref_SetGameLevelFunds(level); SetGameLevelFunds(level); break;
        case 1: ref_SetGameLevel(level); SetGameLevel(level); break;
        default: ref_UpdateGameLevel(); UpdateGameLevel(); break;
        }
        cmp_check("level", i, level);
    }
}

static void run_SetGameLevelFunds(void) { level_case(0); }
static void run_SetGameLevel(void) { level_case(1); }
static void run_UpdateGameLevel(void) { level_case(2); }

static void
funds_case(int which)
{
    int i;

    for (i = 0; i < 4000; i++) {
        int dollars = (int)amount();

        funds_state();
        cmp_sync();
        switch (which) {
        case 0: ref_Spend(dollars); Spend(dollars); break;
        case 1: ref_SetFunds(dollars); SetFunds(dollars); break;
        case 2: ref_UpdateFunds(); UpdateFunds(); break;
        default: ref_ReallyUpdateFunds(); ReallyUpdateFunds(); break;
        }
        cmp_check("funds", i, dollars);
    }
}

static void run_Spend(void) { funds_case(0); }
static void run_SetFunds(void) { funds_case(1); }
static void run_UpdateFunds(void) { funds_case(2); }
static void run_ReallyUpdateFunds(void) { funds_case(3); }

/* Each side names its own copy, since setCityName changes the name in
 * place. CityName must then point at that copy. Both are set back to the
 * same before the globals are compared. */
static void
name_case(int which)
{
    static const char *const names[] = {
        "", "NowHere", "Kobe", "My City", "a.b-c d", "x\x80y\xffz", "____",
        "Rio de Janeiro", "9 to 5", "tab\there"
    };
    char ref[64], port[64];
    int i;

    for (i = 0; i < 10; i++) {
        strcpy(ref, names[i]);
        strcpy(port, names[i]);
        ref_CityName = NULL;
        cmp_sync();
        if (which) {
            ref_setAnyCityName(ref);
            setAnyCityName(port);
        } else {
            ref_setCityName(ref);
            setCityName(port);
        }
        same_text("name", i, ref, port);
        cmp_result("CityName is the name", i, 0, ref_CityName == ref,
                   CityName == port);
        ref_CityName = NULL;
        CityName = NULL;
        cmp_check("name", i, 0);
    }
}

static void run_setCityName(void) { name_case(0); }
static void run_setAnyCityName(void) { name_case(1); }

static void
run_CurrentYear(void)
{
    int i;

    for (i = 0; i < 2000; i++) {
        ref_CityTime = i < 1000 ? state_random(0, 100000) : (long)cmp_random();
        ref_StartingYear = (short)state_random(-2000, 3000);
        cmp_sync();
        cmp_result("year", i, 0, ref_CurrentYear(), CurrentYear());
        cmp_check("year", i, 0);
    }
}

/* Every microsecond position at some seconds, and random times. */
static void
run_TickCount(void)
{
    long i;

    for (i = 0; i < 3000; i++) {
        ref_tk_events__vclock_sec = i < 1000 ? 1000000000L + i % 7 :
            (long)(cmp_random() >> 1);
        ref_tk_events__vclock_usec = i < 1000 ? i * 1000 + i % 1000 :
            state_random(0, 999999);
        cmp_sync();
        cmp_result("ticks", i, 0, ref_TickCount(), TickCount());
        cmp_check("ticks", i, 0);
    }
    ref_tk_events__vclock_sec = 1000000000L;
    ref_tk_events__vclock_usec = 0;
}

const CmpCase cases_util[] = {
    { "makeDollarDecimalStr", run_makeDollarDecimalStr },
    { "Pause", run_Pause },
    { "Resume", run_Resume },
    { "setSpeed", run_setSpeed },
    { "StartMicropolisTimer", run_StartMicropolisTimer },
    { "StopMicropolisTimer", run_StopMicropolisTimer },
    { "Kick", run_Kick },
    { "setSkips", run_setSkips },
    { "SetGameLevelFunds", run_SetGameLevelFunds },
    { "SetGameLevel", run_SetGameLevel },
    { "UpdateGameLevel", run_UpdateGameLevel },
    { "setCityName", run_setCityName },
    { "setAnyCityName", run_setAnyCityName },
    { "CurrentYear", run_CurrentYear },
    { "Spend", run_Spend },
    { "SetFunds", run_SetFunds },
    { "UpdateFunds", run_UpdateFunds },
    { "ReallyUpdateFunds", run_ReallyUpdateFunds },
    { "TickCount", run_TickCount },
    { 0, 0 }
};
