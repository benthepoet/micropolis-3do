/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Disasters (s_disast.c), and the earthquake's timer (w_tk.c's
 * StopEarthquake and DoEarthQuake). DoFlood's case is in mapscan.c. */
#include <stdio.h>
#include "compare.h"
#include "state.h"

#define LOMASK 1023
#define NUCLEAR 816
#define CLOCK_STOP_EARTHQUAKE 3

extern short ref_FloodCnt, ref_FloodX, ref_FloodY, ref_ShakeNow;
extern short ref_DisasterEvent, ref_DisasterWait, ref_GameLevel;
extern short ref_NoDisasters, ref_PolluteAverage, ref_CCx, ref_CCy;
extern short ref_CrashX, ref_CrashY, ref_UserSoundOn;
extern int ref_SoundInitialized;
extern void *ref_earthquake_timer_token;
extern int ref_earthquake_timer_set;
extern short ref_Rand(short);

/* The reference's timers (ref/patches/headless/tk_events.c). */
typedef struct {
    int active;
    long sec, usec;
    unsigned long seq;
    void (*proc)(void *);
    void *data;
} RefTimer;
extern RefTimer ref_tk_events__timers[64];
extern long ref_tk_events__vclock_sec, ref_tk_events__vclock_usec;
extern void *ref_Tk_CreateTimerHandler(int, void (*)(void *), void *);

/* The stand-ins' side (seams.c). */
extern int cmp_cancelled, cmp_timers, cmp_timer_job;
extern long cmp_timer_usec;

#define NOARGS(name) extern int ref_##name(void); extern void name(void);
NOARGS(DoDisasters) NOARGS(ScenarioDisaster) NOARGS(MakeMeltdown)
NOARGS(FireBomb) NOARGS(MakeEarthquake) NOARGS(SetFire) NOARGS(MakeFire)
NOARGS(MakeFlood) NOARGS(DoEarthQuake)
/* As the timer's procedure: the original's has no prototype. */
extern void ref_StopEarthquake(void *), StopEarthquake(void);

/* The original's StopEarthquake as its timers hold it. A case's own use of
 * the name goes through the engine's call counter, so the address is taken
 * from the first timer DoEarthQuake sets (learn_stop). */
static void (*ref_stop)(void *);
extern int ref_Vunerable(int), Vunerable(int);

static void
never(void *data)
{
    (void)data;
}

/* The earthquake's timer as play leaves it (no token), or a real timer of
 * the reference's as its token, so that a cancel shows. */
static void
quake_state(void)
{
    ref_UserSoundOn = (short)(state_random(0, 3) != 0);
    ref_SoundInitialized = state_random(0, 1);
    ref_ShakeNow = (short)state_random(0, 3);
    ref_earthquake_timer_set = state_random(0, 1);
    ref_earthquake_timer_token = NULL;
    if (state_random(0, 3) == 0)
        ref_earthquake_timer_token =
            ref_Tk_CreateTimerHandler(50, never, NULL);
    cmp_cancelled = 0;
    cmp_timers = 0;
    cmp_timer_usec = -1;
    cmp_timer_job = -1;
}

/* After a call: whether the token's timer was cancelled exactly when the
 * port cancelled it, and that the reference set as many StopEarthquake
 * timers as the port, for the same time. All of the reference's timers
 * are then freed. */
static void
quake_timers(const char *what, long a, void *token)
{
    RefTimer *t = (RefTimer *)token;
    int i, made = 0;

    /* A cancelled timer's place may already hold the new one. */
    cmp_result(what, a, -1, t && !(t->active && t->proc == never) ?
               (long)t : 0L, cmp_cancelled);
    for (i = 0; i < 64; i++) {
        RefTimer *r = &ref_tk_events__timers[i];

        if (!r->active || r->proc == never)
            continue;
        made++;
        cmp_result(what, a, -2, r->proc == ref_stop ?
                   CLOCK_STOP_EARTHQUAKE : -1, cmp_timer_job);
        cmp_result(what, a, -3,
                   (r->sec - ref_tk_events__vclock_sec) * 1000000L +
                   r->usec - ref_tk_events__vclock_usec, cmp_timer_usec);
    }
    cmp_result(what, a, -4, made, cmp_timers);
    for (i = 0; i < 64; i++)
        ref_tk_events__timers[i].active = 0;
}

/* A first DoEarthQuake on both sides, from no timer, gives ref_stop. */
static void
learn_stop(void)
{
    int i;

    quake_state();
    ref_earthquake_timer_set = 0;
    cmp_sync();
    ref_DoEarthQuake();
    DoEarthQuake();
    ref_stop = 0;
    for (i = 0; i < 64; i++)
        if (ref_tk_events__timers[i].active &&
            ref_tk_events__timers[i].proc != never)
            ref_stop = ref_tk_events__timers[i].proc;
    cmp_result("first quake", 0, 0, ref_stop != 0, 1);
    cmp_result("first quake", 0, 1, cmp_timer_job, CLOCK_STOP_EARTHQUAKE);
    quake_timers("first quake", 0, NULL);
    cmp_check("first quake", 0, 0);
}

/* A nuclear plant's centre with too little room around it is moved: the
 * meltdown writes from one tile before it to two after, unchecked
 * (BUG-010). With a nuclear plant put somewhere else on some tries. */
static void
next_map(int k)
{
    int x, y;

    state_set(k);
    for (x = 0; x < WORLD_X; x++)
        for (y = 0; y < WORLD_Y; y++)
            if ((ref_Map[x][y] & LOMASK) == NUCLEAR &&
                (x < 1 || x > WORLD_X - 3 || y < 1 || y > WORLD_Y - 3))
                ref_Map[x][y]++;
}

static void
next_globals(int i)
{
    world_random(i);
    ref_FloodCnt = (short)(state_random(0, 1) * state_random(1, 30));
    ref_FloodX = (short)state_random(0, WORLD_X - 1);
    ref_FloodY = (short)state_random(0, WORLD_Y - 1);
    ref_CrashX = (short)state_random(0, WORLD_X - 1);
    ref_CrashY = (short)state_random(0, WORLD_Y - 1);
    ref_GameLevel = (short)state_random(0, 3);
    ref_NoDisasters = (short)(state_random(0, 3) == 0);
    ref_PolluteAverage = (short)(state_random(0, 1) ? state_random(59, 61) :
                                 state_random(0, 120));
    ref_CCx = (short)state_random(0, WORLD_X - 1);
    ref_CCy = (short)state_random(0, WORLD_Y - 1);
    ref_DisasterEvent = 0;
    ref_DisasterWait = 0;
    quake_state();
}

/* A scenario's disaster, with a wait that triggers it or not. */
static void
scenario(void)
{
    static const short waits[] = { 0, 1, 2, 24, 48, 25, 1200, 400 };

    ref_DisasterEvent = (short)state_random(0, 9);
    ref_DisasterWait = state_random(0, 1) ?
        waits[state_random(0, 7)] : (short)state_random(0, 1300);
}

/* A plant to melt down, somewhere it has room. */
static void
put_nuclear(void)
{
    int x = state_random(1, WORLD_X - 3), y = state_random(1, WORLD_Y - 3);

    ref_Map[x][y] = (short)(NUCLEAR | state_random(0, 63) << 10);
}

/* A generator state whose first Rand(range) is 0. */
static void
seed_zero(short range)
{
    unsigned long seed;

    do {
        seed = cmp_random();
        ref_rand__next = seed;
    } while (ref_Rand(range) != 0);
    ref_rand__next = seed;
}

#define EACH(maps, count) \
    int k, i; \
    sprites_start(); \
    learn_stop(); \
    for (k = 0; k < (maps); k++) \
        for (next_map(k * STATES / (maps)), i = 0; i < (count); i++)

#define REF_ARG
#define CALL(name, what, a, b) \
    do { \
        void *token = ref_earthquake_timer_token; \
        cmp_sync(); \
        ref_##name(REF_ARG); \
        name(); \
        quake_timers(what, a, token); \
        cmp_check(what, a, b); \
    } while (0)

/* Every level, scenario and pollution, often with the generator set so
 * that a disaster comes, so each of Rand(8)'s nine answers is reached. */
static void
run_DoDisasters(void)
{
    static const short chance[4] = { 10 * 48, 5 * 48, 60, 10 * 48 };

    EACH(16, 120) {
        next_globals(i);
        if (i % 3 == 0)
            scenario();
        if (i % 5 == 0)
            put_nuclear();
        if (i % 3 != 2 && !ref_DisasterEvent)
            seed_zero(chance[ref_GameLevel]);
        CALL(DoDisasters, "state, try", k, i);
    }
}

static void
run_ScenarioDisaster(void)
{
    EACH(16, 60) {
        next_globals(i);
        scenario();
        if (i % 2)
            put_nuclear();
        CALL(ScenarioDisaster, "state, try", k, i);
    }
}

static void
run_MakeMeltdown(void)
{
    EACH(16, 20) {
        next_globals(i);
        if (i % 3)
            put_nuclear();
        if (i % 3 == 2)         /* two, so the order of the search shows */
            put_nuclear();
        CALL(MakeMeltdown, "state, try", k, i);
    }
}

static void
run_FireBomb(void)
{
    EACH(8, 60) {
        next_globals(i);
        CALL(FireBomb, "state, try", k, i);
    }
}

static void
run_MakeEarthquake(void)
{
    EACH(16, 20) {
        next_globals(i);
        CALL(MakeEarthquake, "state, try", k, i);
    }
}

static void
run_SetFire(void)
{
    EACH(STATES, 30) {
        next_globals(i);
        CALL(SetFire, "state, try", k, i);
    }
}

static void
run_MakeFire(void)
{
    EACH(STATES, 30) {
        next_globals(i);
        CALL(MakeFire, "state, try", k, i);
    }
}

static void
run_MakeFlood(void)
{
    EACH(STATES, 30) {
        next_globals(i);
        CALL(MakeFlood, "state, try", k, i);
    }
}

/* Every tile with every flag, and one past. */
static void
run_Vunerable(void)
{
    long tem, block;

    for (block = -32768; block <= 65536; block += 4096) {
        cmp_sync();
        for (tem = block; tem < block + 4096 && tem <= 65536; tem++)
            cmp_result("tile", tem, 0, ref_Vunerable((int)tem),
                       Vunerable((int)tem));
        cmp_check("tiles from", block, 0);
    }
}

static void
quake_case(int which)
{
    int i;

    state_start();
    learn_stop();
    for (i = 0; i < 400; i++) {
        quake_state();
        ref_tk_events__vclock_usec = state_random(0, 999999);
        if (which)
            CALL(DoEarthQuake, "try", i, 0);
        else {
#undef REF_ARG
#define REF_ARG NULL
            CALL(StopEarthquake, "try", i, 0);
#undef REF_ARG
#define REF_ARG
        }
    }
    ref_tk_events__vclock_usec = 0;
}

static void run_StopEarthquake(void) { quake_case(0); }
static void run_DoEarthQuake(void) { quake_case(1); }

const CmpCase cases_disaster[] = {
    { "DoDisasters", run_DoDisasters },
    { "ScenarioDisaster", run_ScenarioDisaster },
    { "MakeMeltdown", run_MakeMeltdown },
    { "FireBomb", run_FireBomb },
    { "MakeEarthquake", run_MakeEarthquake },
    { "SetFire", run_SetFire },
    { "MakeFire", run_MakeFire },
    { "Vunerable", run_Vunerable },
    { "MakeFlood", run_MakeFlood },
    { "StopEarthquake", run_StopEarthquake },
    { "DoEarthQuake", run_DoEarthQuake },
    { 0, 0 }
};
