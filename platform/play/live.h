/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The game as the city's task runs it, on platform/game: starting a city,
 * one frame, the player's requests, and what the display shows. Plain C89
 * with no 3DO calls. */
#ifndef LIVE_H
#define LIVE_H

#include "../video/chalk.h"
#include "../video/overlay.h"
#include "../video/sprite.h"

typedef struct LivePlace {
    const char *name;
    const char *file;            /* a city's, or NULL for a scenario */
    int scenario;                /* 0, without a file: a new city */
    int sx, sy;                  /* where the view starts */
} LivePlace;

extern const LivePlace live_places[];
extern const int live_nplaces;
#define LIVE_CITIES 24           /* first the cities, */
#define LIVE_SCENARIO(n) (LIVE_CITIES + (n) - 1)     /* 1 to 8, */
#define LIVE_NEW (LIVE_CITIES + 8)                   /* and a new city */

/* The original has no limit. It makes at most one sprite of each of its 8
 * types besides explosions, which last a few frames each. */
#define LIVE_SPRITES 128

/* What the display shows beside the map: a copy of the core's values. */
typedef struct LiveShown {
    int year, month;             /* month 0 to 11 */
    long funds;
    long people;                 /* the evaluation's, or -1 before one */
    int stopped;                 /* paused */
    int priority;                /* 0 to 4 */
    int options;                 /* a bit each, in live_header's order */
    int tool;                    /* the core's */
    int tax;                     /* percent */
    int demand[3];               /* the original's gauge: -15 to 15 */
    int bolts;                   /* unpowered buildings show their bolt */
    int shake_x, shake_y;
    int nsprites;
    SvSprite sprites[LIVE_SPRITES];
} LiveShown;

/* The requests. Each is one of the original's menu entries. */
#define LIVE_PLACE 1             /* arg: LIVE_GAME(place, level) */
/* place: an index into live_places. level: a new city's, 0 to 2, easy to
 * hard. The others have their own. */
#define LIVE_GAME(place, level) ((place) + 256 * (level))
#define LIVE_PLACE_OF(arg) ((arg) % 256)
#define LIVE_LEVEL_OF(arg) ((arg) / 256)
#define LIVE_PRIORITY 2          /* 0 to 4 */
#define LIVE_PAUSE 3             /* arg: 1 to pause, 0 to go on */
#define LIVE_DISASTER 4          /* an index into live_disasters */
#define LIVE_TOOL 5              /* the original's tool state, 0 to 17 */
/* The tool's button: pressed, moved to another tile while it is down, and let
 * go. arg: the tile, LIVE_AT(x, y). */
#define LIVE_DOWN 6
#define LIVE_DRAG 7
#define LIVE_UP 8
#define LIVE_OPTION 9            /* twice live_header's option, and 1 for on */
/* Only for a test script's sake: the game itself doesn't ask for these yet. */
#define LIVE_PAN 10              /* LIVE_AT: a script's pan to that tile */
#define LIVE_BUDGET 11           /* its "budget open" */
#define LIVE_TAX 12
#define LIVE_SPEED 13            /* its "speed": 0 to 3 */
#define LIVE_TILES_X 120               /* the map's size in tiles */
#define LIVE_TILES_Y 100
#define LIVE_AT(x, y) ((x) * LIVE_TILES_Y + (y))
/* The original's menu (whead.tcl), in its order. */
extern const char *const live_disasters[];
extern const int live_ndisasters;

/* The place's file on the disc, for the host to check before it asks for
 * the place (docs/STUB_SPEC.md, section 5). Not a new city's, which has none.
 * to holds LIVE_PATH bytes. */
#define LIVE_PATH 64
void live_file(int place, char *to);
/* Starts the program with a place. Call it once. level is a new city's: 0 to
 * 2, easy to hard. */
void live_start(int place, int level);
/* For a comparison with a test script: the calls its header makes. Straight
 * after live_start. options: its 8, in docs/SCRIPT_FORMAT.md's order, or NULL
 * to leave them as they are. */
#define LIVE_OPTIONS 8
#define LIVE_ANIMATION 5         /* which of them that is */
void live_header(int priority, int speed, const int *options);
/* The original's size of a tool, in tiles. The bigger ones reach a tile up and
 * left of the cursor's. */
int live_tool_size(int tool);
/* Between two frames only (docs/STUB_SPEC.md, section 2). */
void live_request(int kind, int arg);
/* 1 while no frame may run: paused, or a scenario was lost. */
int live_stopped(void);
/* Runs to the end of the next frame. Returns its virtual length in us, or
 * -1 if nothing is left to run. Not while live_stopped. */
long live_frame(void);
/* How the scenario ended since the last call, for its screen, or 0. A win
 * without one, with Notices off, doesn't count. */
#define LIVE_WON 1
#define LIVE_LOST 2
int live_ending(void);
const unsigned short *live_map(void);
/* The chalk's lines, or NULL if there are none. Ask anew for each picture. */
const Chalk *live_chalk(void);
/* Before live_start: room for two of them. */
void live_chalk_room(Chalk *two);
/* The simulation's own arrays, for the overlays. They stay where they are. */
void live_areas(OvData *to);
void live_show(LiveShown *to);

#endif
