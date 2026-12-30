/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The game as the city's task runs it, on platform/game: starting a city,
 * one frame, the player's requests, and what the display shows. Plain C89
 * with no 3DO calls. */
#ifndef LIVE_H
#define LIVE_H

#include "../video/overlay.h"
#include "../video/sprite.h"

typedef struct LivePlace {
    const char *name;
    const char *file;            /* a city's, or NULL for a scenario */
    int scenario;
    int sx, sy;                  /* where the view starts */
} LivePlace;

extern const LivePlace live_places[];
extern const int live_nplaces;

/* The original has no limit. It makes at most one sprite of each of its 8
 * types besides explosions, which last a few frames each. */
#define LIVE_SPRITES 128

/* What the display shows beside the map: a copy of the core's values. */
typedef struct LiveShown {
    int year, month;             /* month 0 to 11 */
    long funds;
    long people;                 /* the evaluation's, or -1 before one */
    int stopped;                 /* paused, or lost */
    int lost;                    /* a scenario was lost */
    int bolts;                   /* unpowered buildings show their bolt */
    int shake_x, shake_y;
    int nsprites;
    SvSprite sprites[LIVE_SPRITES];
} LiveShown;

/* The requests. Each is one of the original's menu entries. */
#define LIVE_PLACE 1             /* arg: an index into live_places */
#define LIVE_PRIORITY 2          /* 0 to 4 */
#define LIVE_PAUSE 3             /* arg: 1 to pause, 0 to go on */
#define LIVE_DISASTER 4          /* an index into live_disasters */
extern const char *const live_disasters[];
extern const int live_ndisasters;

/* The place's file on the disc, for the host to check before it asks for
 * the place (docs/STUB_SPEC.md, section 5). to holds LIVE_PATH bytes. */
#define LIVE_PATH 64
void live_file(int place, char *to);
/* Starts the program with a place. Call it once. */
void live_start(int place);
/* For a comparison with a test script: the calls its header makes. Straight
 * after live_start. */
void live_header(void);
/* Between two frames only (docs/STUB_SPEC.md, section 2). */
void live_request(int kind, int arg);
/* 1 while no frame may run: paused, or a scenario was lost. */
int live_stopped(void);
/* Runs to the end of the next frame. Returns its virtual length in us, or
 * -1 if nothing is left to run. Not while live_stopped. */
long live_frame(void);
const unsigned short *live_map(void);
/* The simulation's own arrays, for the overlays. They stay where they are. */
void live_areas(OvData *to);
void live_show(LiveShown *to);

#endif
