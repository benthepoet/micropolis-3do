/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Runs button presses on the city as the disc does, on the PC, and writes
 * what a script's result file has (docs/SCRIPT_FORMAT.md, section 5), for
 * inputcheck.py. It uses the script runner's files and memory.
 * Usage: inputtest PLACE SEED FRAMES EVERY FILE. Lines with "R" are the
 * requests. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../core/sim.h"
#include "../../core/platform_api.h"
#include "../game/game.h"
#include "../runner/statehash.h"
#include "live.h"
#include "replay.h"

static int seed, done;
static char resources[] = "ref/micropolis-activity/res/";

void
GameFatal(const char *msg)
{
    fprintf(stderr, "inputtest: fatal: %s\n", msg);
    exit(2);
}

int
SeedValue(void)
{
    return seed;
}

static void
show(int kind, int arg)
{
    printf("R %d %d %d\n", done, kind, arg);
}

/* What the display gets of the chalk's lines must be the core's lines, though
 * only what changes is added to it. */
static void
check_chalk(void)
{
    static unsigned char want[120][100], got[120][100];
    const Chalk *c = live_chalk();
    const Ink *ink;
    int i, k;

    if (c == NULL && sim->overlay == NULL)
        return;
    if (c == NULL || sim->overlay == NULL)
        GameFatal("chalk: one has lines and the other none");
    memset(want, 0, sizeof want);
    memset(got, 0, sizeof got);
    for (ink = sim->overlay; ink != NULL; ink = ink->next) {
        int x = ink->x, y = ink->y;

        if (ink->length == 1)
            want[x / 16][y / 16] |= CK_DOT;
        for (i = 1; i < ink->length; i++) {
            int tx = x / 16, ty = y / 16, dx, dy;

            x += ink->points[i].x;
            y += ink->points[i].y;
            dx = x / 16 - tx;
            dy = y / 16 - ty;
            if (dy < 0 || (dy == 0 && dx < 0)) {
                tx += dx;
                ty += dy;
                dx = -dx;
                dy = -dy;
            }
            want[tx][ty] |= dy == 0 ? CK_RIGHT : dx == 0 ? CK_DOWN :
                            dx > 0 ? CK_RIGHT_DOWN : CK_LEFT_DOWN;
        }
    }
    if (memcmp(want, c->at, sizeof want) != 0)
        GameFatal("chalk: not the core's lines");
    for (i = 0; i < c->nstrokes; i++) {
        unsigned long s = c->strokes[i];
        int kind = CK_KIND(s), x = CK_X(s), y = CK_Y(s);

        for (k = 0; k < CK_STEPS(s) + (kind == CK_DOT); k++) {
            if (got[x][y] & kind || !(want[x][y] & kind))
                GameFatal("chalk: a step is in two strokes, or in no line");
            got[x][y] |= kind;
            x += kind == CK_LEFT_DOWN ? -1 : kind != CK_DOWN;
            y += kind != CK_RIGHT;
        }
    }
    /* With a full list some are missing. */
    if (c->nstrokes < CK_STROKES && memcmp(want, got, sizeof want) != 0)
        GameFatal("chalk: not the strokes of its lines");
}

int
main(int argc, char **argv)
{
    static char text[2000000];
    static Chalk chalk[2];
    long size;
    int frames, every;
    FILE *f;

    if (argc != 6 || (f = fopen(argv[5], "rb")) == NULL)
        return 1;
    size = (long)fread(text, 1, sizeof text, f);
    fclose(f);
    if (size == (long)sizeof text)
        return 1;
    seed = atoi(argv[2]);
    frames = atoi(argv[3]);
    every = atoi(argv[4]);
    ResourceDir = resources;
    replay_show = show;
    replay_read(text, size);
    live_chalk_room(chalk);
    live_start(atoi(argv[1]), replay_level);
    live_header(replay_priority, replay_speed, replay_options);
    for (;;) {
        replay_frame(done);
        check_chalk();
        if (done == frames)
            break;
        if (live_stopped() || live_frame() < 0)
            GameFatal("no frame is due");
        done++;
        if (done % every == 0 || done == frames)
            printf("F %d %ld %ld %08lx %08lx\n", done, (long)CityTime,
                   (long)TotalFunds, state_hash(), CallHash);
    }
    return 0;
}
