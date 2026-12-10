/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Pace probe for the original GUI game (M0a).
 *
 * Linked into the unmodified game as one extra object. A constructor
 * starts a thread that, every 20 ms, reads the original's own
 * counters and appends them to $PACE_LOG with a CLOCK_MONOTONIC time:
 *
 *   t_ms sim_loops Fcycle Spdcycle CityTime SimSpeed sim_delay sim_skips
 *
 * It only reads. The reads are unsynchronised but each counter is one
 * aligned int, short or long on i386, so a sample sees either the old
 * or the new value. Without PACE_LOG it does nothing.
 *
 * A frame is one sim_loop() (sim_loops); a sim step is one Simulate()
 * phase (Fcycle, which wraps at 1024); CityTime advances once per 16
 * steps. pace.py turns the log into rates.
 */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

extern int sim_loops;
extern short Fcycle;
extern short Spdcycle;
extern long CityTime;        /* QUAD is long on Linux (mac.h) */
extern short SimSpeed;
extern int sim_delay;
extern int sim_skips;

static FILE *pace_log;

static long now_ms(void)
{
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

static void *pace_thread(void *arg)
{
  struct timespec period = { 0, 20000000L };
  (void)arg;
  for (;;) {
    fprintf(pace_log, "%ld %d %d %d %ld %d %d %d\n", now_ms(), sim_loops,
            (int)Fcycle, (int)Spdcycle, CityTime, (int)SimSpeed, sim_delay,
            sim_skips);
    fflush(pace_log);
    nanosleep(&period, NULL);
  }
  return NULL;
}

__attribute__((constructor))
static void pace_start(void)
{
  const char *path = getenv("PACE_LOG");
  pthread_t th;
  if (path == NULL) return;
  pace_log = fopen(path, "w");
  if (pace_log == NULL) return;
  pthread_create(&th, NULL, pace_thread, NULL);
}
