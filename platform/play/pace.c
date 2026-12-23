/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README. */
#include "pace.h"

/* Real time that passes between two calls is never more than this, so that
 * nothing overflows after a long pause. */
#define MOST_US 10000000L

void
pace_ran(Pace *p, long virtual_us)
{
    p->ahead += virtual_us;
    p->last = virtual_us;
}

int
pace_wait(Pace *p, long real_us)
{
    if (real_us < 0 || real_us > MOST_US)
        real_us = MOST_US;
    p->ahead -= real_us;
    if (p->ahead < -3 * p->last)
        p->ahead = -3 * p->last;
    return p->ahead > 0;
}
