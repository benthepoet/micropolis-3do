/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README.
 *
 * The menu (menu.h). Its words are the original's (whead.tcl, and UIDisaster
 * in micropolis.tcl), but for the last line. */
#include "menu.h"
#include "../video/menuview.h"

#include "event.h"
#include "stdio.h"

#define E_BUDGET 0
#define E_EVALUATION 1
#define E_GRAPH 2
#define E_MAPS 3
#define E_DISASTERS 4
#define E_OPTIONS 5
#define E_SPEED 6
#define E_SAVE 7
#define E_CITY 8
#define E_TESTING 9                  /* goes when the game is done */
#define ENTRIES 10

static const char *const entries[ENTRIES] = {
    "Budget", "Evaluation", "Graph", "Maps", "Disasters", "Options", "Speed",
    "Save City", "Choose City!", "Testing"
};
/* In live_header's order. */
static const char *const options[LIVE_OPTIONS] = {
    "Auto Budget", "Auto Goto", "Auto Bulldoze", "Disasters", "Sound",
    "Animation", "Messages", "Notices"
};
#define SPEEDS 5
static const char *const speeds[SPEEDS + 1] = {
    "Super Fast", "Fast", "Normal", "Slow", "Super Slow", "Pause"
};
/* In live_disasters' order. */
static const char *const actions[] = {
    "release a monster?", "start a fire?", "bring on a flood?",
    "have a nuclear meltdown?", "spin up a tornado?", "cause an earthquake?"
};

#define T_FOLLOW 0
#define T_PICTURES 1
#define T_FIGURES 2
#define T_CHOICES 3                  /* the rest only show a time */
#define T_MENU 3
#define T_START 4
#define T_BRIEF 5
#define T_MAP 6
#define T_LINES 7
static const char *const tests[T_LINES] = {
    "Follow", "Pictures", "Figures", "Menu ms", "Start ms", "Briefing ms",
    "Map ms"
};

const MenuRate mn_rates[] = { { 2, 3 }, { 3, 3 }, { 2, 4 }, { 4, 4 } };
#define RATES ((int)(sizeof mn_rates / sizeof mn_rates[0]))

/* The kinds of sprite, by the original's numbers (sim.h, TRA and on). */
#define SPRITE_TYPES 8
static const char *const kinds[SPRITE_TYPES + 1] = {
    "nothing", "train", "helicopter", "airplane", "ship", "monster",
    "tornado", "explosion", "bus"
};

int mn_rate, mn_figures, mn_follow;
MenuTimes mn_times;

static int entry = E_MAPS;
static int beside;                   /* the line's own lines are there */
static int line;                     /* of those */
static int asking, yes;              /* a disaster's question */
/* Of the two screens, how many aren't right, and how many have something else
 * around it. */
static int stale, whole;
static long drawn;                   /* what they show of the city */

/* Before the screens of M7 and M8. And a lost game takes only a speed
 * or a place (live_request). */
static int dim(int e, const LiveShown *now)
{
    return e == E_BUDGET || e == E_EVALUATION || e == E_GRAPH || e == E_SAVE ||
           (now->lost && (e == E_DISASTERS || e == E_OPTIONS));
}

/* How many lines an entry has beside it, and how many of them one can be on. */
static int lines_of(int e)
{
    return e == E_DISASTERS ? live_ndisasters : e == E_OPTIONS ? LIVE_OPTIONS :
           e == E_SPEED ? SPEEDS + 1 : e == E_TESTING ? T_LINES : 0;
}

static int choices_of(int e, const LiveShown *now)
{
    return e == E_TESTING ? T_CHOICES :
           e == E_SPEED && now->lost ? SPEEDS : lines_of(e);
}

static int turn(int v, int by, int n)
{
    return (v + by + n) % n;
}

static void go(int by, const LiveShown *now)
{
    do
        entry = turn(entry, by, ENTRIES);
    while (dim(entry, now));
}

/* The kind of sprite after this one (by 1) or before it (-1) of those there
 * are, by number: the same if there is no other, and 0 if there are none.
 * by 0: this one, or the one after. */
static int next_type(const LiveShown *now, int type, int by)
{
    int n, i;

    if (type == 0)
        type = 1;
    for (n = 0; n < SPRITE_TYPES + 1; n++) {
        int t = turn(type - 1, by == 0 ? n : by * (n + 1),
                     SPRITE_TYPES * (SPRITE_TYPES + 1)) % SPRITE_TYPES + 1;

        for (i = 0; i < now->nsprites; i++)
            if (now->sprites[i].type == t)
                return t;
    }
    return 0;
}

static void all_anew(void)
{
    stale = whole = 2;
}

void mn_open(const LiveShown *now)
{
    beside = asking = 0;
    if (dim(entry, now))
        go(1, now);
    mn_follow = next_type(now, mn_follow, 0);
    all_anew();
}

void mn_show(int what, const LiveShown *now)
{
    mn_open(now);
    line = yes = 0;
    asking = what >= 20;
    beside = what >= 10;
    entry = asking ? E_DISASTERS : what % 10;
    if (asking)
        line = what - 20;
}

/* A, or Left and Right (by -1 or 1) where there is something to choose from. */
static int use(int by, int a, const LiveShown *now, int (*ask)(int, int))
{
    switch (entry) {
    case E_DISASTERS:
        if (a) {
            asking = 1;
            yes = 0;
            all_anew();
        }
        break;
    case E_OPTIONS:
        if (a)
            ask(LIVE_OPTION, 2 * line + !(now->options >> line & 1));
        break;
    case E_SPEED:
        if (a && line == SPEEDS)
            ask(LIVE_PAUSE, !now->stopped);
        else if (a)
            ask(LIVE_PRIORITY, SPEEDS - 1 - line);
        break;
    case E_TESTING:
        if (line == T_FOLLOW) {
            mn_follow = next_type(now, mn_follow, by);
            if (a && mn_follow != 0)
                return MN_FOLLOW;
        } else if (line == T_PICTURES)
            mn_rate = turn(mn_rate, a ? 1 : by, RATES);
        else if (a || by != 0)
            mn_figures = !mn_figures;
        break;
    }
    return MN_STAY;
}

int mn_buttons(u32 pressed, const LiveShown *now, int (*ask)(int, int))
{
    int by = (pressed & ControlDown) ? 1 : (pressed & ControlUp) ? -1 : 0;
    int side = (pressed & ControlRight) ? 1 : (pressed & ControlLeft) ? -1 : 0;
    int a = (pressed & ControlA) != 0;
    int back = (pressed & (ControlB | ControlC)) != 0;

    if (pressed & ControlStart)
        return MN_LEFT;
    if (pressed != 0)
        stale = 2;
    if (asking) {
        if (by != 0)
            yes = !yes;
        else if (a && yes) {
            ask(LIVE_DISASTER, line);
            return MN_LEFT;
        } else if (a || back) {
            asking = 0;
            all_anew();
        }
        return MN_STAY;
    }
    if (beside) {
        if (by != 0)
            line = turn(line, by, choices_of(entry, now));
        else if (back) {
            beside = 0;
            all_anew();
        } else if (a || side != 0)
            return use(side, a, now, ask);
        return MN_STAY;
    }
    if (by != 0)
        go(by, now);
    else if (back)
        return MN_LEFT;
    else if (a && entry == E_MAPS)
        return MN_MAP;
    else if (a && entry == E_CITY)
        return MN_START;
    else if ((a || side > 0) && lines_of(entry) > 0) {
        beside = 1;                  /* over what is there */
        line = 0;
    }
    return MN_STAY;
}

int mn_due(const LiveShown *now)
{
    /* The city does what was asked for while the menu is there. */
    long city = now->options | (long)now->stopped << 8 |
                (long)now->priority << 9;

    if (city != drawn)
        stale = 2;
    drawn = city;
    return whole > 0 ? MN_ALL : stale > 0 ? MN_LINES : MN_SAME;
}

static const char *ms(char *to, unsigned long us)
{
    sprintf(to, "%lu.%lu", us / 1000UL, us % 1000UL / 100UL);
    return to;
}

/* The lines beside the entry. */
static void fill(MuLine *l, const LiveShown *now)
{
    static char text[T_LINES][32];
    char a[16], b[16], c[16];
    int i, n = lines_of(entry);

    for (i = 0; i < n; i++, l++) {
        l->value = "";
        l->on = l->dim = 0;
        if (entry == E_DISASTERS)
            l->text = live_disasters[i];
        else if (entry == E_OPTIONS) {
            l->text = options[i];
            l->on = now->options >> i & 1;
            l->value = l->on ? "On" : "Off";
        } else if (entry == E_SPEED) {
            l->text = speeds[i];
            l->on = 1;
            l->dim = i == SPEEDS && now->lost;
            if (i == SPEEDS)
                l->value = now->stopped ? "On" : "";
            else if (now->priority == SPEEDS - 1 - i)
                l->value = "*";
        } else {
            l->text = tests[i];
            l->on = 1;
            l->value = text[i];
        }
    }
    if (entry != E_TESTING)
        return;
    sprintf(text[T_FOLLOW], "%s", kinds[mn_follow]);
    sprintf(text[T_PICTURES], "%d/%d", 60 / mn_rates[mn_rate].moving,
            60 / mn_rates[mn_rate].still);
    sprintf(text[T_FIGURES], "%s", mn_figures ? "On" : "Off");
    ms(text[T_MENU], mn_times.menu);
    ms(text[T_START], mn_times.start);
    ms(text[T_BRIEF], mn_times.brief);
    sprintf(text[T_MAP], "%s, %s, %s", ms(a, mn_times.map_made),
            ms(b, mn_times.map_whole), ms(c, mn_times.map_moved));
    (l - n + T_FIGURES)->on = mn_figures;
}

void mn_draw(Item bitmap, const LiveShown *now, int due)
{
    MuLine all[ENTRIES], own[MU_LINES];
    int i;

    if (asking)
        mu_question(bitmap, due == MN_ALL, actions[line], yes);
    else {
        for (i = 0; i < ENTRIES; i++) {
            all[i].text = entries[i];
            all[i].value = "";
            all[i].on = 0;
            all[i].dim = dim(i, now);
        }
        if (beside)
            fill(own, now);
        mu_lines(bitmap, due == MN_ALL, all, ENTRIES, entry, own,
                 beside ? lines_of(entry) : 0, line);
    }
    if (stale > 0)
        stale--;
    if (whole > 0)
        whole--;
}
