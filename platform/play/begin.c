/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The screens before a game and after a scenario (begin.h).
 */
#include "begin.h"

#include "blockfile.h"
#include "debug.h"
#include "event.h"
#include "mem.h"
#include "stdio.h"

#include "../game/game.h"
#include "../video/bars.h"
#include "../video/startview.h"
#include "host.h"
#include "live.h"
#include "startart.h"

#define SCENARIOS 8
#define ROW_CITIES 1                 /* of the Start screen's */
#define ROW_FIRST 2                  /* the first scenario's */
#define ROWS (ROW_FIRST + SCENARIOS)
#define MAP_AT 3120                  /* the map in a city's file */

/* The pictures' files. */
#define P_NONE 0
#define P_TITLE 1
#define P_START 2
#define P_CITIES 3
#define P_BRIEF (P_CITIES + SP_PAGES)
#define P_WON (P_BRIEF + SCENARIOS)
#define P_LOST (P_WON + 1)

/* The display writes what it wants, and the city's task has it when both are
 * the same: then it leaves the files alone, and the display may use them. What
 * is wanted can change, and change back, while the disc is read. */
static volatile int want_picture, have_picture;
static volatile int want_map = -1, have_map = -1;    /* a place, or -1 */
#define MAP_AGAIN (-2)
#define READING (-3)                 /* neither the old nor the new */
static volatile int bad_map;         /* it can't be read */
static const Picture *volatile picture;

static volatile int screen;
static int back;
static int row, city, level;
static int going;                    /* A was pressed: once the map is there */
static int stale;                    /* screens that aren't right */
static int shown;                    /* the last one drawn */
static int looks;                    /* bg_buttons since it came */
static int with_map;                 /* what they show */
static int blank = 2;                /* screens never drawn on */

int bg_screen(void)
{
    return screen;
}

/* After any change. */
static void want(void)
{
    int p = P_NONE, map = -1;

    if (screen == BG_TITLE)
        p = P_TITLE;
    else if (screen == BG_START) {
        p = P_START;
        if (row >= ROW_FIRST)
            map = LIVE_SCENARIO(row - ROW_FIRST + 1);
    } else if (screen == BG_CITIES) {
        p = P_CITIES + city / SP_CITY_ROWS;
        map = city;
    } else if (screen == BG_BRIEF) {
        p = P_BRIEF + row - ROW_FIRST;
        map = LIVE_SCENARIO(row - ROW_FIRST + 1);
    } else if (screen == BG_WON)
        p = P_WON;
    else if (screen == BG_LOST)
        p = P_LOST;
    want_picture = p;
    want_map = map;
    stale = 2;
    going = 0;
}

void bg_open(int which, int way_back)
{
    screen = which;
    back = way_back;
    row = city = 0;
    shown = BG_NONE;
    want();
}

/* The game's map stays for it (bg_used). */
static int start(int place)
{
    screen = BG_NONE;
    want_picture = P_NONE;
    return LIVE_GAME(place, level);
}

static int turn(int v, int by, int n)
{
    return (v + by + n) % n;
}

static int ended(void)
{
    return screen == BG_WON || screen == BG_LOST;
}

int bg_buttons(u32 pressed)
{
    int by = (pressed & ControlDown) ? 1 : (pressed & ControlUp) ? -1 : 0;
    int page = (pressed & ControlRight) ? 1 : (pressed & ControlLeft) ? -1 : 0;
    int step = (pressed & ControlRightShift) ? 1 :
               (pressed & ControlLeftShift) ? -1 : 0;
    int ready = have_map == want_map;

    /* While the disc is read something else is still on the screen, and the
     * buttons were pressed for that. A counts only for the row that shows. */
    if (shown != screen)
        return BG_NOTHING;
    if (stale == 2 || looks < (ended() ? BG_LOOKS_END : BG_LOOKS))
        pressed &= ~ControlA;
    if (looks < BG_LOOKS_END)
        looks++;
    if (ended()) {
        if (!(pressed & ControlA))
            return BG_NOTHING;
        if (screen == BG_LOST) {
            bg_open(BG_START, 0);
            return BG_NOTHING;
        }
        bg_open(BG_NONE, 0);
        return BG_LEFT;
    }
    if (screen == BG_TITLE) {
        if (pressed & ControlStart)
            bg_open(BG_START, 0);
        return BG_NOTHING;
    }
    if (screen == BG_BRIEF) {
        if (pressed & (ControlB | ControlC)) {
            screen = BG_START;
            want();
        } else if ((pressed & ControlA) && ready && stale == 0)
            return start(want_map);
        return BG_NOTHING;
    }
    if (pressed & ControlB) {
        if (screen == BG_CITIES) {
            screen = BG_START;
            want();
        } else if (back) {
            bg_open(BG_NONE, 0);
            return BG_LEFT;
        }
        return BG_NOTHING;
    }
    if (screen == BG_START && step != 0) {
        level = turn(level, step, 3);
        stale = 2;
    }
    if (screen == BG_START && by != 0) {
        row = turn(row, by, ROWS);
        want();
        return BG_NOTHING;
    }
    if (screen == BG_CITIES && (by != 0 || page != 0)) {
        /* Both pages are full. */
        city = turn(city, by != 0 ? by : page * SP_CITY_ROWS, SP_CITIES);
        want();
        return BG_NOTHING;
    }
    if (pressed & ControlA) {
        if (screen == BG_START && row < ROW_FIRST) {
            if (row != ROW_CITIES)
                return start(LIVE_NEW);
            screen = BG_CITIES;
            want();
            return BG_NOTHING;
        }
        going = 1;
        if (ready && bad_map) {
            have_map = MAP_AGAIN;
            return BG_NOTHING;
        }
    }
    if (going && ready) {
        going = 0;
        if (bad_map)
            return BG_NOTHING;
        if (screen == BG_CITIES)
            return start(want_map);
        screen = BG_BRIEF;
        want();
    }
    return BG_NOTHING;
}

static void draw_black(Item bitmap)
{
    static u32 none[2];
    static CCB cel;

    bars_plain(&cel, none);
    bars_stretch(&cel, 0, 0, 320, 240);
    cel.ccb_Flags |= CCB_LAST;
    DrawCels(bitmap, &cel);
}

int bg_behind(void)
{
    return ended() && have_picture == want_picture && stale > 0;
}

int bg_draw(Item bitmap)
{
    static char error[48];
    int ready = want_map >= 0 && have_map == want_map;
    SpList l;

    if (ready != with_map) {
        with_map = ready;
        stale = 2;
    }
    if (have_picture != want_picture) {
        if (blank == 0)
            return 0;
        blank--;
        draw_black(bitmap);
        return 1;
    }
    if (stale == 0 || (screen == BG_BRIEF && !ready))
        return 0;
    stale--;
    if (shown != screen)
        looks = 0;
    shown = screen;
    blank = 0;
    if (screen == BG_TITLE)
        sp_title(bitmap, picture);
    else if (ended())
        sp_over(bitmap, picture);
    else if (screen == BG_BRIEF) {
        bars_top = bars_bottom = 0;
        sp_brief(bitmap, picture,
                 (const unsigned short *)(host_kept() + MAP_AT));
    } else {
        l.back = picture;
        l.cities = screen == BG_CITIES;
        l.row = l.cities ? city % SP_CITY_ROWS : row;
        l.level = level;
        l.small = ready && !bad_map;
        l.way_back = back;
        error[0] = 0;
        if (ready && bad_map)
            sprintf(error, "Can't read %.30s", live_places[want_map].name);
        l.error = error;
        sp_list(bitmap, &l);
    }
    return 1;
}

/* ---- the city's task ------------------------------------------------------ */

static void read_picture(int n)
{
    char name[32];
    s32 size = 0;

    if (n == P_TITLE)
        sprintf(name, "m1/title.pic");
    else if (n == P_START)
        sprintf(name, "m1/start.pic");
    else if (n < P_BRIEF)
        sprintf(name, "m1/load%d.pic", n - P_CITIES + 1);
    else if (n < P_WON)
        sprintf(name, "m1/brief%d.pic", n - P_BRIEF + 1);
    else
        sprintf(name, n == P_WON ? "m1/won.pic" : "m1/lost.pic");
    picture = (const Picture *)LoadFile(name, &size, MEMTYPE_VRAM);
    if (picture == NULL || !sp_whole(picture, (long)size))
        GameFatal("can't read the disc");
}

int bg_serve(void)
{
    int any = 0, n = want_picture;

    if (n != have_picture) {
        have_picture = READING;
        if (picture != NULL)
            UnloadFile((void *)picture);
        picture = NULL;
        if (n != P_NONE)
            read_picture(n);
        have_picture = n;
        any = 1;
    }
    n = want_map;
    if (n != have_map) {
        char path[LIVE_PATH];

        have_map = READING;
        if (n < 0)
            host_drop();
        else {
            live_file(n, path);
            bad_map = !host_ready(path, CITY_BYTES);
            if (bad_map)
                kprintf("play: can't read place %d\n", n);
            else
                sp_small((const unsigned short *)(host_kept() + MAP_AT));
        }
        have_map = n;
        any = 1;
    }
    return any;
}

void bg_used(void)
{
    host_drop();                     /* another row's, before a new city */
    want_map = have_map = -1;
}
