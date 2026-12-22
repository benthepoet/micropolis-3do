/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README.
 *
 * The virtual clock, its timers and the idle queue, in the order the
 * original's Tk runs them. ref/patches/headless/tk_events.c is the same
 * for the reference. Running code takes no virtual time: only ClockStep
 * moves the clock, to the next timer. A full queue stops the program: to
 * lose a job would send the game another way than the original's. */
#include "string.h"

#include "../../core/sim.h"
#include "../../core/platform_api.h"
#include "game.h"

/* As many as the reference has. An earthquake during another one leaves its
 * timer running (BUG-013), so a script can have many. */
#define MAX_TIMERS 64
#define MAX_IDLE 256

typedef struct Timer {
    int token;                   /* 0: free */
    long sec, usec;              /* when it is due */
    int job;
} Timer;

static long now_sec = 1000000000L, now_usec = 0;
static Timer timers[MAX_TIMERS];
static int last_token;
static int idle[MAX_IDLE];
static int idle_count;

void
ClockNow(long *sec, long *usec)
{
    *sec = now_sec;
    *usec = now_usec;
}

static void
run(int job)
{
    switch (job) {
    case CLOCK_START_TIMER:
        ReallyStartMicropolisTimer();
        break;
    case CLOCK_DELAYED_UPDATE:
        DelayedUpdate();
        break;
    case CLOCK_STOP_EARTHQUAKE:
        StopEarthquake();
        break;
    case CLOCK_SIM_TIMER:
        MicropolisTimerProc();
        break;
    case CLOCK_FIRE_BOMB:
        FireBomb();
        break;
    }
}

int
ClockTimer(long usec, int job)
{
    int i;

    for (i = 0; i < MAX_TIMERS && timers[i].token != 0; i++)
        ;
    if (i == MAX_TIMERS)
        GameFatal("clock: too many timers");
    timers[i].sec = now_sec + usec / 1000000L;
    timers[i].usec = now_usec + usec % 1000000L;
    if (timers[i].usec >= 1000000L) {
        timers[i].usec -= 1000000L;
        timers[i].sec++;
    }
    timers[i].job = job;
    timers[i].token = ++last_token;
    return timers[i].token;
}

void
ClockCancel(int token)
{
    int i;

    if (token == 0)
        return;
    for (i = 0; i < MAX_TIMERS; i++)
        if (timers[i].token == token)
            timers[i].token = 0;
}

void
ClockIdle(int job)
{
    if (idle_count == MAX_IDLE)
        GameFatal("clock: too many idle jobs");
    idle[idle_count++] = job;
}

void
ClockIdleCancel(int job)
{
    int i, j;

    for (i = 0, j = 0; i < idle_count; i++)
        if (idle[i] != job)
            idle[j++] = idle[i];
    idle_count = j;
}

/* Runs the jobs queued now, oldest first. Jobs they queue wait for the
 * next pass, and cancelling one of these no longer stops it, as in Tk. */
static int
run_idle(void)
{
    int batch[MAX_IDLE];
    int i, n = idle_count;

    if (n == 0)
        return 0;
    memcpy(batch, idle, n * sizeof(int));
    idle_count = 0;
    for (i = 0; i < n; i++)
        run(batch[i]);
    return 1;
}

void
ClockSettle(void)
{
    while (run_idle())
        ;
}

/* The timer due first. A tie goes to the one made first. */
static Timer *
first_timer(void)
{
    Timer *best = NULL, *t;

    for (t = timers; t < timers + MAX_TIMERS; t++) {
        if (t->token == 0)
            continue;
        if (best == NULL || t->sec < best->sec ||
            (t->sec == best->sec &&
             (t->usec < best->usec ||
              (t->usec == best->usec && t->token < best->token))))
            best = t;
    }
    return best;
}

int
ClockStep(void)
{
    Timer *t = first_timer();
    int job;

    if (t == NULL || t->sec > now_sec ||
        (t->sec == now_sec && t->usec > now_usec)) {
        if (run_idle())
            return 1;
        if (t == NULL)
            return 0;
        now_sec = t->sec;
        now_usec = t->usec;
    }
    job = t->job;
    t->token = 0;
    run(job);
    return 1;
}
