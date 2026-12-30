/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README.
 *
 * Only this file calls the core while a city runs, and live_show, live_map
 * and live_areas only read it. What it does could be written as a test script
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
    { "Rio de Janeiro", NULL, 8, MIDDLE },
    { "Haight", "haight.cty", 0, MIDDLE },
    { "New city", NULL, 0, MIDDLE }
};
const int live_nplaces = (int)(sizeof live_places / sizeof live_places[0]);

const char *const live_disasters[] = {
    "Monster", "Tornado", "Earthquake", "Fire", "Flood", "Meltdown"
};
const int live_ndisasters =
    (int)(sizeof live_disasters / sizeof live_disasters[0]);

void
live_file(int place, char *to)
{
    const LivePlace *p = &live_places[place];

    if (p->file != NULL)
        sprintf(to, "%s/%s", CITIES, p->file);
    else
        sprintf(to, "%s/snro.%d", SCENARIOS, p->scenario * 111);
}

/* There is no budget screen yet, so a budget that opens is answered at once
 * with the player's Continue: once a year if the city's own option says so,
 * and when it can't pay. */
static void
answer(void)
{
    if (budget_open)
        BudgetContinue();
}

void
live_start(int place, int level)
{
    static char path[LIVE_PATH];
    const LivePlace *p = &live_places[place];

    if (p->file != NULL) {
        live_file(place, path);
        Startup = -2;
        StartupName = path;
    } else if (p->scenario == 0) {
        Startup = -1;
        StartupGameLevel = level;
    } else
        Startup = p->scenario;
    StartGame();
    answer();
}

static void
set_option(int option, int on)
{
    switch (option) {
    case 0: SetAutoBudget(on); break;
    case 1: GameEditorAutoGoto(on); break;
    case 2: SetAutoBulldoze(on); break;
    case 3: SetDisasters(on); break;
    case 4: SetSound(on); break;
    case 5: SetDoAnimation(on); break;
    case 6: SetDoMessages(on); break;
    case 7: SetDoNotices(on); break;
    }
}

/* A script's header sets every option, so a run that is to be compared with
 * one must make the same calls. They change no option. */
void
live_header(int priority, int speed, const int *options)
{
    int now[LIVE_OPTIONS], i;

    if (options == NULL) {
        now[0] = autoBudget;
        now[1] = 0;
        now[2] = autoBulldoze;
        now[3] = !NoDisasters;
        now[4] = UserSoundOn;
        now[5] = DoAnimation;
        now[6] = DoMessages;
        now[7] = DoNotices;
        options = now;
    }
    GamePriority(priority);
    GameSpeed(speed);
    for (i = 0; i < LIVE_OPTIONS; i++)
        set_option(i, options[i]);
    answer();
}

int
live_tool_size(int tool)
{
    /* Chalk and eraser have 0. */
    return toolSize[tool] ? toolSize[tool] : 1;
}

/* The middle of a tile, as a point of the editor's window. It looks at that
 * tile first, so every tile can be reached (docs/STUB_SPEC.md, section 7). */
static void
use_tool(int kind, int arg)
{
    int x = editor_w >> 1, y = editor_h >> 1;

    EditorLook(arg / LIVE_TILES_Y * 16 + 8, arg % LIVE_TILES_Y * 16 + 8);
    if (kind == LIVE_DOWN)
        GameToolDown(0, x, y);
    else if (kind == LIVE_DRAG)
        GameToolDrag(x, y);
    else
        GameToolUp(x, y);
}

void
live_request(int kind, int arg)
{
    char path[LIVE_PATH];

    if (kind == LIVE_PLACE) {
        if (live_places[arg].file != NULL) {
            live_file(arg, path);
            GameLoadCity(path);
        } else if (live_places[arg].scenario == 0)
            GameNewCity(0);
        else
            GameLoadScenario(live_places[arg].scenario);
    } else if (kind == LIVE_PRIORITY)
        GamePriority(arg);
    else if (game_lost)
        return;
    else if (kind == LIVE_PAUSE) {
        if ((SimSpeed == 0) != (arg != 0))
            GameTogglePause();
    } else if (kind == LIVE_TOOL)
        GameSetTool(arg);
    else if (kind == LIVE_DOWN || kind == LIVE_DRAG || kind == LIVE_UP)
        use_tool(kind, arg);
    else if (kind == LIVE_OPTION)
        set_option(arg / 2, arg % 2);
    else if (kind == LIVE_PAN)
        GamePan(arg / LIVE_TILES_Y * 16 + 8, arg % LIVE_TILES_Y * 16 + 8);
    else if (kind == LIVE_BUDGET)
        BudgetOpen();
    else if (kind == LIVE_TAX)
        SetTaxRate(arg);
    else if (kind == LIVE_SPEED)
        GameSpeed(arg);
    else if (kind == LIVE_DISASTER) {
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
live_areas(OvData *to)
{
    to->density = PopDensity[0];
    to->traffic = TrfDensity[0];
    to->pollution = PollutionMem[0];
    to->crime = CrimeMem[0];
    to->land = LandValueMem[0];
    to->growth = RateOGMem[0];
    to->fire = FireRate[0];
    to->police = PoliceMapEffect[0];
}

/* As the original's drawValve and SetDemand (w_update.c). */
static int
gauge(int valve)
{
    int v = valve < 0 ? -valve : valve;

    v = (v > 1500 ? 1500 : v) / 100;
    return valve < 0 ? -v : v;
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
    to->tool = editor_view->tool_state;
    to->tax = CityTax;
    to->demand[0] = gauge(RValve);
    to->demand[1] = gauge(CValve);
    to->demand[2] = gauge(IValve);
    to->bolts = flagBlink <= 0;
    to->shake_x = editor_shake_x;
    to->shake_y = editor_shake_y;
    /* As the original's DrawObjects and DrawSprite (w_sprite.c). */
    for (s = sim->sprite; s != NULL && n < LIVE_SPRITES; s = s->next) {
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
