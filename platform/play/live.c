/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README.
 *
 * Only this file calls the core while a city runs, and live_show and
 * live_map only read it. What it does could be written as a test script
 * (docs/SCRIPT_FORMAT.md), and playcheck.py does that. */
#include "string.h"
#include "stdio.h"

#include "../../core/sim.h"
#include "../../core/w_sim.h"
#include "../../core/platform_api.h"
#include "../game/game.h"
#include "live.h"

#define CITIES "ref/micropolis-activity/cities"
#define SCENARIOS "ref/micropolis-activity/res"
/* The view's place when a game starts: the original's 960, 800 in the
 * middle (game.c, init_editor). */
#define MIDDLE 800, 680

const LivePlace live_places[] = {
    { "Deadwood", "deadwood.cty", 0, 1600, 1200 },
    { "Yokohama", "yokohama.cty", 0, 944, 1360 },
    { "Happy Isle", "happisle.cty", 0, 416, 912 },
    { "Medieval Isle", "med_isle.cty", 0, 1200, 976 },
    { "Wet City", "wetcity.cty", 0, 1168, 752 },
    { "Kobe", "kobe.cty", 0, 1040, 1168 },
    { "Dullsville", NULL, 1, MIDDLE },
    { "San Francisco", NULL, 2, MIDDLE },
    { "Hamburg", NULL, 3, MIDDLE },
    { "Bern", NULL, 4, MIDDLE },
    { "Tokyo", NULL, 5, MIDDLE },
    { "Detroit", NULL, 6, MIDDLE },
    { "Boston", NULL, 7, MIDDLE },
    { "Rio de Janeiro", NULL, 8, MIDDLE }
};
const int live_nplaces = (int)(sizeof live_places / sizeof live_places[0]);

const char *const live_disasters[] = {
    "Monster", "Tornado", "Earthquake", "Fire", "Flood", "Meltdown"
};
const int live_ndisasters =
    (int)(sizeof live_disasters / sizeof live_disasters[0]);

static int priority = 2;

/* As a script's header, in its order. There is no budget screen yet, so
 * the budget is automatic, which a loaded city's file may not say. */
static void
settings(void)
{
    GamePriority(priority);
    GameSpeed(3);
    SetAutoBudget(1);
    GameEditorAutoGoto(0);
    SetAutoBulldoze(1);
    SetDisasters(1);
    SetSound(1);
    SetDoAnimation(1);
    SetDoMessages(1);
    SetDoNotices(1);
}

void
live_file(int place, char *to)
{
    const LivePlace *p = &live_places[place];

    if (p->file != NULL)
        sprintf(to, "%s/%s", CITIES, p->file);
    else
        sprintf(to, "%s/snro.%d", SCENARIOS, p->scenario * 111);
}

/* A city short of money opens the budget, whatever the option says. Without
 * a screen for it, it is cancelled at once, as "answer budget cancel". */
static void
answer(void)
{
    if (budget_open)
        BudgetCancel();
}

void
live_start(int place)
{
    static char path[LIVE_PATH];
    const LivePlace *p = &live_places[place];

    if (p->file != NULL) {
        live_file(place, path);
        Startup = -2;
        StartupName = path;
    } else
        Startup = p->scenario;
    StartGame();
    settings();
    answer();
}

void
live_request(int kind, int arg)
{
    char path[LIVE_PATH];

    if (kind == LIVE_PLACE) {
        if (live_places[arg].file != NULL) {
            live_file(arg, path);
            GameLoadCity(path);
        } else
            GameLoadScenario(live_places[arg].scenario);
        settings();
    } else if (kind == LIVE_PRIORITY)
        GamePriority(priority = arg);
    else if (game_lost)
        return;
    else if (kind == LIVE_PAUSE) {
        if ((SimSpeed == 0) != (arg != 0))
            GameTogglePause();
    } else if (kind == LIVE_DISASTER) {
        switch (arg) {
        case 0: GameMonster(); break;
        case 1: MakeTornado(); break;
        case 2: MakeEarthquake(); break;
        case 3: MakeFire(); break;
        case 4: MakeFlood(); break;
        case 5: MakeMeltdown(); break;
        }
    }
    answer();
}

int
live_stopped(void)
{
    return SimSpeed == 0;
}

long
live_frame(void)
{
    static long sec, usec;
    long now_sec, now_usec, length;
    int frame = sim_loops;

    ClockNow(&sec, &usec);
    while (sim_loops == frame)
        if (!ClockStep())
            return -1;
    ClockNow(&now_sec, &now_usec);
    length = (now_sec - sec) * 1000000L + (now_usec - usec);
    answer();
    return length;
}

const unsigned short *
live_map(void)
{
    return (const unsigned short *)Map[0];
}

void
live_show(LiveShown *to)
{
    SimSprite *s;
    int n = 0;

    to->year = (int)(CityTime / 48) + StartingYear;
    to->month = (int)(CityTime % 48) >> 2;
    to->funds = (long)TotalFunds;
    to->people = (long)CityPop;
    to->stopped = live_stopped();
    to->lost = game_lost;
    to->bolts = flagBlink <= 0;
    to->shake_x = editor_shake_x;
    to->shake_y = editor_shake_y;
    /* As the original's DrawObjects and DrawSprite (w_sprite.c). */
    for (s = sim->sprite; s != NULL && n < SV_MAX; s = s->next) {
        if (s->frame == 0)
            continue;
        to->sprites[n].x = s->x + s->x_offset;
        to->sprites[n].y = s->y + s->y_offset;
        to->sprites[n].type = s->type;
        to->sprites[n].frame = s->frame;
        n++;
    }
    to->nsprites = n;
}
