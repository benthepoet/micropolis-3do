/* SPDX-License-Identifier: GPL-3.0-or-later */
/* pace.c on the PC: how many frames run in simulated real time. The loop is
 * main.c's: a frame, then waits of one blank (16,667 us). */
#include <stdio.h>

#include "pace.h"

#define BLANK 16667L

static int failed;

/* Frames that run in ms of real time, each taking work us of it. */
static long
frames(long ms, long spacing, long work)
{
    Pace p = { 0, 0 };
    long now = 0, seen = 0, n = 0;

    while (now < ms * 1000L) {
        now += work;
        n++;
        pace_ran(&p, spacing);
        while (pace_wait(&p, now - seen)) {
            seen = now;
            now = (now / BLANK + 1) * BLANK;
        }
        seen = now;
    }
    return n;
}

static void
expect(const char *what, long got, long low, long high)
{
    int ok = got >= low && got <= high;

    printf("%s: %ld, want %ld to %ld%s\n", what, got, low, high,
           ok ? "" : ": FAILED");
    failed |= !ok;
}

int
main(void)
{
    Pace p = { 0, 0 };
    long n;

    /* STUB_SPEC section 6: 40, 10 and 2 frames a second. */
    expect("Normal, 60 s", frames(60000L, 25000L, 15000L), 2395L, 2405L);
    expect("Slow, 60 s", frames(60000L, 100000L, 15000L), 598L, 602L);
    expect("Super Slow, 60 s", frames(60000L, 500000L, 15000L), 119L, 122L);
    /* Falling behind: every frame runs, one after another. */
    expect("Normal, 40 ms of work", frames(60000L, 25000L, 40000L), 1500L, 1501L);
    expect("Fast, 20 ms of work", frames(60000L, 5000L, 20000L), 3000L, 3001L);
    /* After a frame a second late, three run at once and no more. */
    pace_ran(&p, 25000L);
    pace_wait(&p, 1000000L);
    for (n = 0; n < 100; n++) {
        pace_ran(&p, 25000L);
        if (pace_wait(&p, 0L))
            break;
    }
    expect("Caught up after 1 s", n, 3L, 3L);
    /* After a wrapped or huge reading the city still runs. */
    pace_ran(&p, 25000L);
    expect("A bad reading waits", (long)pace_wait(&p, -5L), 0L, 0L);
    return failed;
}
