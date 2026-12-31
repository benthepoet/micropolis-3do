/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README. */
#include "live.h"
#include "../input/cursor.h"
#include "replay.h"

int replay_level, replay_priority, replay_speed, replay_options[LIVE_OPTIONS];
void (*replay_show)(int kind, int arg);

static const char *at, *end;
static int due, more;
static Cursor cursor;

/* The next number, or -1 at the end. */
static int
number(void)
{
    int v = 0;

    while (at < end && (*at < '0' || *at > '9'))
        at++;
    if (at >= end)
        return -1;
    while (at < end && *at >= '0' && *at <= '9')
        v = v * 10 + (*at++ - '0');
    return v;
}

static int
now(int kind, int arg)
{
    if (replay_show)
        replay_show(kind, arg);
    live_request(kind, arg);
    if (kind == LIVE_PLACE)          /* as main.c does */
        cu_start(&cursor, LIVE_TILES_X / 2, LIVE_TILES_Y / 2);
    return 1;
}

void
replay_read(const char *text, long size)
{
    int i;

    at = text;
    end = text + size;
    replay_level = number();
    replay_priority = number();
    replay_speed = number();
    for (i = 0; i < LIVE_OPTIONS; i++)
        replay_options[i] = number();
    due = number();
    more = due >= 0;
    cu_start(&cursor, LIVE_TILES_X / 2, LIVE_TILES_Y / 2);
}

void
replay_frame(int done)
{
    while (more && due == done) {
        int kind = number(), a = number(), b = number();

        if (kind == REPLAY_BUTTONS)
            cu_buttons(&cursor, (unsigned)a, 2, now);
        else if (kind == REPLAY_TAKE)
            cu_take(&cursor, a, now);
        else
            now(a, b);
        due = number();
        more = due >= 0;
    }
}
