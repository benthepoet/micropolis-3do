/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The screens before a game (begin.c) on the PC, with random buttons. The
 * display's task can come in anywhere in the city's, so here it does in the
 * middle of each reading of the disc and of each making of the small map. What
 * it draws from must be there, and the right one, and a game must start only
 * with the file that was on the screen. Some files can't be read. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "begin.h"
#include "blockfile.h"
#include "event.h"
#include "../game/game.h"
#include "../video/bars.h"
#include "../video/startview.h"
#include "host.h"
#include "live.h"

#define FILES 40                     /* pictures that were read */
static struct { Picture head; char name[32]; int alive; } files[FILES];
static int nread;
static char kept[128];               /* the city's file, or "" */
static char small_of[128];           /* the small map's */
static char city_file[27120];
static int inside;                   /* the display's task is running */
static int early, drew, started, refused, errors, briefs, between;
static int went_wrong;               /* the last city's file is bad */
int bars_top, bars_bottom;
const LivePlace live_places[LIVE_NEW + 1];

void live_file(int place, char *to)
{
    sprintf(to, "city %d", place);
}

static unsigned long next = 1;

static int any(int n)
{
    next = (next * 1103515245UL + 12345UL) & 0x7fffffffUL;
    return (int)(next >> 16) % n;
}

static void bad(const char *what)
{
    printf("begintest: %s, after %d pictures\n", what, drew);
    exit(1);
}

void GameFatal(const char *msg)
{
    bad(msg);
}

static void display(void);

/* The city's task is working: the display may come in. */
static void meanwhile(void)
{
    int n = any(4);

    if (inside)
        bad("the display's task reads the disc");
    between++;
    while (n-- > 0)
        display();
}

void *LoadFile(const char *name, s32 *size, unsigned long type)
{
    int i = nread++ % FILES;

    (void)type;
    if (files[i].alive)
        bad("pictures aren't given back");
    meanwhile();
    files[i].alive = 1;
    strcpy(files[i].name, name);
    *size = 1;
    return &files[i].head;
}

void UnloadFile(void *p)
{
    int i;

    for (i = 0; i < FILES; i++)
        if (p == &files[i].head && files[i].alive) {
            files[i].alive = 0;
            files[i].name[0] = '\0';
            meanwhile();
            return;
        }
    bad("a picture is given back twice");
}

int sp_whole(const Picture *p, long size)
{
    (void)p;
    return size == 1;
}

/* A quarter of the readings fail. */
int host_ready(const char *name, long size)
{
    if (size != CITY_BYTES)
        bad("a city's size");
    if (strcmp(kept, name) == 0)
        return 1;
    kept[0] = '\0';
    meanwhile();
    went_wrong = any(4) == 0;
    if (!went_wrong)
        strcpy(kept, name);
    return !went_wrong;
}

const char *host_kept(void)
{
    return kept[0] ? city_file : NULL;
}

void host_drop(void)
{
    kept[0] = '\0';
    meanwhile();
}

void sp_small(const unsigned short *map)
{
    if ((const char *)map != city_file + 3120)
        bad("the small map isn't of the city's file");
    small_of[0] = '\0';
    meanwhile();
    strcpy(small_of, kept);
}

static int shows = -1;               /* the last picture: its screen */
static int looks;                    /* at the buttons, since it came */
static int with_map;                 /* and whether it has a map, or an error */
static int seen_row, seen_level;     /* and what is chosen on it */

/* What the display draws from. */
static void picture_is(const Picture *p, const char *name)
{
    int i;

    for (i = 0; i < FILES; i++)
        if (p == &files[i].head) {
            if (!files[i].alive || strcmp(files[i].name, name) != 0)
                bad(name);
            return;
        }
    bad("no picture");
}

void sp_title(Item bitmap, const Picture *title)
{
    (void)bitmap;
    picture_is(title, "m1/title.pic");
    shows = BG_TITLE;
}

static void map_is(int place)
{
    char path[LIVE_PATH];

    live_file(place, path);
    if (strcmp(small_of, path) != 0 || strcmp(kept, path) != 0)
        bad("another city's map");
}

/* Where the display's buttons have gone: the test's own account of it. */
static int screen, row, city, level, back;

void sp_list(Item bitmap, const SpList *l)
{
    char name[32];
    int place = screen == BG_CITIES ? city : row >= 2 ? LIVE_CITIES + row - 2 : -1;

    (void)bitmap;
    if (l->cities != (screen == BG_CITIES) || l->level != level ||
        l->row != (l->cities ? city % 12 : row) || l->way_back != back)
        bad("another row, level or screen");
    sprintf(name, l->cities ? "m1/load%d.pic" : "m1/start.pic", city / 12 + 1);
    picture_is(l->back, name);
    if (l->small && (place < 0 || l->error[0] != 0))
        bad("a map for a row without one");
    if (l->small)
        map_is(place);
    errors += l->error[0] != 0;
    seen_row = l->cities ? city : row;
    seen_level = level;
    shows = screen;
    with_map = l->small || l->error[0] != 0;
}

void sp_brief(Item bitmap, const Picture *brief, const unsigned short *map)
{
    char name[32];

    (void)bitmap;
    sprintf(name, "m1/brief%d.pic", row - 1);
    picture_is(brief, name);
    if ((const char *)map != city_file + 3120 || screen != BG_BRIEF)
        bad("a briefing without its map");
    map_is(LIVE_CITIES + row - 2);
    briefs++;
    shows = screen;
}

static int ends;

void sp_over(Item bitmap, const Picture *notice)
{
    (void)bitmap;
    picture_is(notice, screen == BG_WON ? "m1/won.pic" : "m1/lost.pic");
    ends++;
    shows = screen;
}

void bars_plain(CCB *c, u32 *colour)
{
    (void)colour;
    memset(c, 0, sizeof *c);
}

void bars_stretch(CCB *c, int x, int y, int w, int h)
{
    (void)c;
    (void)x;
    (void)y;
    (void)w;
    (void)h;
}

void DrawCels(Item bitmap, CCB *c)
{
    (void)bitmap;
    (void)c;
}

static int still, settled;           /* nobody presses anything */
static int chosen = -1;              /* a game: LIVE_PLACE's arg */

static void display(void)
{
    static const u32 one[] = { ControlUp, ControlDown, ControlDown,
        ControlDown, ControlLeft, ControlRight, ControlLeftShift,
        ControlRightShift, ControlA, ControlA, ControlA, ControlB, ControlC,
        ControlStart };
    u32 b = 0;
    int game, was = screen, seen, end = was == BG_WON || was == BG_LOST;

    if (chosen != -1 || still)
        return;                      /* main.c shows "Loading" */
    if (any(3) > 0)
        b = one[any((int)(sizeof one / sizeof one[0]))];
    if (any(20) == 0)
        b |= one[any((int)(sizeof one / sizeof one[0]))];
    inside = 1;
    /* Buttons are for what is on the screen. */
    seen = shows == was && (was == BG_TITLE || was == BG_BRIEF || end ||
        (seen_level == level && seen_row == (was == BG_CITIES ? city : row)));
    if (shows == was && looks++ < (end ? BG_LOOKS_END : BG_LOOKS))
        seen = 0;
    game = bg_buttons(b);
    screen = bg_screen();
    if (!seen && (b & ControlA) && !(b & (ControlB | ControlC)) &&
        (screen != was || game != BG_NOTHING))
        bad("A for something that isn't on the screen");
    if (shows != was) {
        if (screen != was || game != BG_NOTHING)
            bad("a button for another screen");
        b = 0;
        early++;
    }
    if (was == BG_START || was == BG_CITIES) {
        int by = (b & ControlDown) ? 1 : (b & ControlUp) ? -1 : 0;
        int page = (b & ControlRight) ? 12 : (b & ControlLeft) ? -12 : 0;

        if (was == BG_START && !(b & ControlB)) {
            level = (level + ((b & ControlRightShift) ? 1 :
                              (b & ControlLeftShift) ? 2 : 0)) % 3;
            row = (row + by + 10) % 10;
        }
        if (was == BG_CITIES && !(b & ControlB))
            city = (city + (by ? by : page) + 24) % 24;
    }
    if (was == BG_WON && screen != (game == BG_LEFT ? BG_NONE : BG_WON))
        bad("winning leads to another screen");
    if ((was == BG_TITLE || was == BG_LOST) && screen == BG_START)
        row = city = back = 0;
    if (game >= 0) {
        if (LIVE_LEVEL_OF(game) != level || screen != BG_NONE ||
            LIVE_PLACE_OF(game) != (was == BG_CITIES ? city : was == BG_BRIEF ?
                                    LIVE_CITIES + row - 2 : LIVE_NEW))
            bad("another game");
        if (LIVE_PLACE_OF(game) != LIVE_NEW)
            map_is(LIVE_PLACE_OF(game));
        chosen = game;
    } else if (game == BG_LEFT) {
        if (was != BG_WON && (!back || was != BG_START))
            bad("nothing to go back to");
        chosen = -2;
    } else {
        int behind = bg_behind(), n = ends;

        was = shows;
        drew += bg_draw(0);
        if (behind != (ends != n))
            bad("the city isn't behind the notice, or is drawn for nothing");
        /* A second look has nothing to do, but for the other screen. */
        if (bg_draw(0) && bg_draw(0))
            bad("drawn three times for two screens");
        if (shows != was)
            looks = 0;
    }
    inside = 0;
}

int main(void)
{
    long i;
    int game;

    bg_open(BG_TITLE, 0);
    screen = BG_TITLE;
    for (i = 0; i < 400000L; i++) {
        display();
        if (any(3) == 0)
            bg_serve();
        /* Left alone, it must end up with all that is wanted. */
        if (any(50) == 0 && chosen == -1) {
            still = 1;
            while (bg_serve())
                ;
            inside = 1;
            looks += shows == screen;
            game = bg_buttons(0);    /* A may have waited for the map */
            if (game >= 0)
                chosen = game;
            screen = bg_screen();
            inside = 0;
            if (screen != BG_NONE) {
                while (bg_serve())
                    ;
                inside = 1;
                game = shows;
                while (bg_draw(0))
                    ;
                if (shows != game)
                    looks = 0;
                inside = 0;
                if (shows != screen || ((screen == BG_START ||
                    screen == BG_CITIES) && with_map !=
                    (screen == BG_CITIES || row >= 2)))
                    bad("something is missing at the end");
                settled++;
            } else if (chosen == -1)
                bad("it closed without a game");
            still = 0;
        }
        if (chosen != -1) {
            if (chosen >= 0) {
                char path[LIVE_PATH];
                int place = LIVE_PLACE_OF(chosen);

                if (any(2))
                    bg_serve();
                if (place != LIVE_NEW) {
                    live_file(place, path);
                    if (strcmp(kept, path) != 0)
                        bad("the game's file isn't the one on the screen");
                    kept[0] = '\0';  /* the core has opened it */
                }
                bg_used();
                if (kept[0] != '\0')
                    bad("a city's file stays in memory");
                started++;
            } else
                refused++;
            chosen = -1;
            screen = any(4) ? BG_START : any(2) ? BG_WON : BG_LOST;
            bg_open(screen, back = screen == BG_START && any(2));
            shows = -1;
            row = city = 0;
        }
    }
    printf("begin: %d pictures, %d of a briefing, %d of an end and %d of a file that can't be "
           "read, %d games started and %d screens left, with the display coming "
           "in %d times and %d looks at the buttons too early\n", drew, briefs,
           ends, errors, started, refused, between, early);
    if (started < 1000 || refused < 100 || settled < 1000 || errors < 1000 || briefs < 1000 || ends < 1000)
        bad("too few of something");
    return 0;
}
