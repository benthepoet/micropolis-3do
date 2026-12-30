/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Runs button presses on the city as the disc does, on the PC, and writes
 * what a script's result file has (docs/SCRIPT_FORMAT.md, section 5), for
 * inputcheck.py. It uses the script runner's files and memory.
 * Usage: inputtest PLACE SEED FRAMES EVERY FILE. Lines with "R" are the
 * requests. */
#include <stdio.h>
#include <stdlib.h>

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

int
main(int argc, char **argv)
{
    static char text[2000000];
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
    live_start(atoi(argv[1]), replay_level);
    live_header(replay_priority, replay_speed, replay_options);
    for (;;) {
        replay_frame(done);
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
