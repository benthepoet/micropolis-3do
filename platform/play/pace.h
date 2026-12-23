/* SPDX-License-Identifier: GPL-3.0-or-later */
/* When a frame may run (docs/TIMEBASE.md, section 5; docs/STUB_SPEC.md,
 * section 6): frames keep their virtual times, and real time only decides
 * when each one runs. Late frames are caught up, at most three. */
#ifndef PACE_H
#define PACE_H

typedef struct Pace {
    long ahead;                  /* us the city is ahead of real time */
    long last;                   /* the last frame's virtual length, us */
} Pace;

/* A frame has run, virtual us after the one before. */
void pace_ran(Pace *p, long virtual_us);
/* real us have passed since the last call. Returns 1 if the next frame must
 * still wait. */
int pace_wait(Pace *p, long real_us);

#endif
