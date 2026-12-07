/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Headless reference: the parts of Tk and Tcl the simulation can observe.
 *
 * Part of the reviewed patch layer (ref/patches/README.md).
 *
 *  - A virtual clock. gettimeofday() is wrapped at link time so every
 *    clock read in the pinned source gets the virtual time. The clock
 *    only moves when the event loop advances it to the next timer.
 *    Running code takes zero virtual time.
 *  - Tk timer and idle-callback queues, so the original's own
 *    StartMicropolisTimer -> MicropolisTimerProc -> sim_loop chain drives
 *    the frames, with its NeedRest, ShakeNow and earthquake-timer logic.
 *  - Tcl_Eval as called by the game (Eval() in w_tk.c and friends). Each
 *    call is a UI callback, so it is logged and folded into the call-log
 *    hash before the real Tcl 6.4 evaluator runs it. Tcl's internal calls
 *    go straight to TclRealEval (renamed at build time) and are not logged.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include "tcl.h"
#include "tk.h"
#include "headless.h"

/* ---- virtual clock ---------------------------------------------------- */

/* Fixed epoch so nothing depends on the real date. */
#define VCLOCK_EPOCH_SEC 1000000000L

static long vclock_sec = VCLOCK_EPOCH_SEC;
static long vclock_usec = 0;

static void vclock_advance_to(long sec, long usec)
{
  if (sec > vclock_sec || (sec == vclock_sec && usec > vclock_usec)) {
    vclock_sec = sec;
    vclock_usec = usec;
  }
}

void hl_vclock_get(long *sec, long *usec)
{
  *sec = vclock_sec;
  *usec = vclock_usec;
}

int __wrap_gettimeofday(struct timeval *tv, void *tz)
{
  (void)tz;
  if (tv != NULL) {
    tv->tv_sec = vclock_sec;
    tv->tv_usec = vclock_usec;
  }
  return 0;
}

/* ---- timers ----------------------------------------------------------- */

#define MAX_TIMERS 64

typedef struct HlTimer {
  int active;
  long sec, usec;          /* deadline */
  unsigned long seq;       /* creation order breaks ties */
  Tk_TimerProc *proc;
  ClientData data;
} HlTimer;

static HlTimer timers[MAX_TIMERS];
static unsigned long timer_seq = 0;

static Tk_TimerToken add_timer(long delay_usec, Tk_TimerProc *proc,
                               ClientData data)
{
  int i;
  HlTimer *t;

  for (i = 0; i < MAX_TIMERS; i++) {
    if (!timers[i].active) break;
  }
  if (i == MAX_TIMERS) {
    hl_fatal("timer queue full");
  }
  t = &timers[i];
  t->active = 1;
  t->sec = vclock_sec + delay_usec / 1000000L;
  t->usec = vclock_usec + delay_usec % 1000000L;
  if (t->usec >= 1000000L) {
    t->usec -= 1000000L;
    t->sec++;
  }
  t->seq = timer_seq++;
  t->proc = proc;
  t->data = data;
  return (Tk_TimerToken)t;
}

Tk_TimerToken Tk_CreateTimerHandler(int milliseconds, Tk_TimerProc *proc,
                                    ClientData clientData)
{
  return add_timer((long)milliseconds * 1000L, proc, clientData);
}

Tk_TimerToken Tk_CreateMicroTimerHandler(int seconds, int microseconds,
                                         Tk_TimerProc *proc,
                                         ClientData clientData)
{
  return add_timer((long)seconds * 1000000L + (long)microseconds, proc,
                   clientData);
}

void Tk_DeleteTimerHandler(Tk_TimerToken token)
{
  HlTimer *t = (HlTimer *)token;
  if (t != NULL) t->active = 0;
}

static HlTimer *earliest_timer(void)
{
  int i;
  HlTimer *best = NULL;

  for (i = 0; i < MAX_TIMERS; i++) {
    HlTimer *t = &timers[i];
    if (!t->active) continue;
    if (best == NULL ||
        t->sec < best->sec ||
        (t->sec == best->sec && t->usec < best->usec) ||
        (t->sec == best->sec && t->usec == best->usec && t->seq < best->seq)) {
      best = t;
    }
  }
  return best;
}

/* ---- idle callbacks --------------------------------------------------- */

#define MAX_IDLE 256

typedef struct HlIdle {
  Tk_IdleProc *proc;
  ClientData data;
} HlIdle;

static HlIdle idles[MAX_IDLE];
static int idle_count = 0;

void Tk_DoWhenIdle(Tk_IdleProc *proc, ClientData clientData)
{
  if (idle_count == MAX_IDLE) {
    hl_fatal("idle queue full");
  }
  idles[idle_count].proc = proc;
  idles[idle_count].data = clientData;
  idle_count++;
}

void Tk_CancelIdleCall(Tk_IdleProc *proc, ClientData clientData)
{
  int i, j;

  for (i = 0, j = 0; i < idle_count; i++) {
    if (idles[i].proc == proc && idles[i].data == clientData) continue;
    idles[j++] = idles[i];
  }
  idle_count = j;
}

/* Run the idle callbacks queued right now, oldest first. Callbacks they
   queue run on the next pass, as in Tk. Returns 1 if any ran. */
int hl_run_idle(void)
{
  int n = idle_count, i;
  HlIdle batch[MAX_IDLE];

  if (n == 0) return 0;
  memcpy(batch, idles, n * sizeof(HlIdle));
  idle_count = 0;
  for (i = 0; i < n; i++) {
    (*batch[i].proc)(batch[i].data);
  }
  return 1;
}

/*
 * One event-loop step, in Tk 3.x order: a timer that is already due,
 * else the pending idle callbacks, else advance the virtual clock to the
 * earliest timer and fire it. Returns 0 when nothing is left to do (the
 * simulation is paused and waiting on the UI).
 */
int hl_do_one_event(void)
{
  HlTimer *t = earliest_timer();

  if (t != NULL &&
      (t->sec < vclock_sec || (t->sec == vclock_sec && t->usec <= vclock_usec))) {
    Tk_TimerProc *proc = t->proc;
    ClientData data = t->data;
    t->active = 0;
    (*proc)(data);
    return 1;
  }
  if (hl_run_idle()) return 1;
  if (t != NULL) {
    Tk_TimerProc *proc = t->proc;
    ClientData data = t->data;
    vclock_advance_to(t->sec, t->usec);
    t->active = 0;
    (*proc)(data);
    return 1;
  }
  return 0;
}

int Tk_DoOneEvent(int flags)
{
  /* Only reached from DelayedMap-style "drain idle events" loops. */
  if (flags & TK_IDLE_EVENTS) return hl_run_idle();
  return hl_do_one_event();
}

unsigned long TkCurrentTime(void)
{
  return (unsigned long)(vclock_sec * 1000L + vclock_usec / 1000L);
}

/* ---- Tk_GetUid -------------------------------------------------------- */

/* Uids are unique string pointers. A linear table is enough here. */
#define MAX_UIDS 512
static char *uids[MAX_UIDS];
static int uid_count = 0;

Tk_Uid Tk_GetUid(char *string)
{
  int i;
  for (i = 0; i < uid_count; i++) {
    if (strcmp(uids[i], string) == 0) return uids[i];
  }
  if (uid_count == MAX_UIDS) hl_fatal("uid table full");
  uids[uid_count] = (char *)malloc(strlen(string) + 1);
  strcpy(uids[uid_count], string);
  return uids[uid_count++];
}

/* ---- Tcl -------------------------------------------------------------- */

extern int TclRealEval(Tcl_Interp *interp, char *cmd, int flags,
                       char **termPtr);

Tcl_Interp *Tcl_CreateExtendedInterp(void)
{
  /* TclX's extended commands are not used by the headless script. */
  return Tcl_CreateInterp();
}

int Tcl_Eval(Tcl_Interp *interp, char *cmd, int flags, char **termPtr)
{
  hl_calllog(cmd);
  return TclRealEval(interp, cmd, flags, termPtr);
}
