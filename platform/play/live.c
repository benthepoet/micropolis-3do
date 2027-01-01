/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README.
 *
 * Only this file calls the core while a city runs, and live_show, live_map,
 * live_areas and what is under them for the chalk only read it. What it does could be written as a test script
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

/* In the order of the list of cities and the Start screen (tools/ui/mockups.py),
 * which LIVE_SCENARIO and LIVE_NEW know. */
const LivePlace live_places[] = {
    { "About", "about.cty", 0, MIDDLE },
    { "Bad News", "badnews.cty", 0, MIDDLE },
    { "Bluebird", "bluebird.cty", 0, MIDDLE },
    { "Bruce", "bruce.cty", 0, MIDDLE },
    { "Deadwood", "deadwood.cty", 0, 1600, 1200 },
    { "Finnigan", "finnigan.cty", 0, MIDDLE },
    { "Fred's", "freds.cty", 0, MIDDLE },
    { "Haight", "haight.cty", 0, MIDDLE },
    { "Happy Isle", "happisle.cty", 0, 416, 912 },
    { "Joffburg", "joffburg.cty", 0, MIDDLE },
    { "Kamakura", "kamakura.cty", 0, MIDDLE },
    { "Kobe", "kobe.cty", 0, 1040, 1168 },
    { "Kowloon", "kowloon.cty", 0, MIDDLE },
    { "Kyoto", "kyoto.cty", 0, MIDDLE },
    { "Line City", "linecity.cty", 0, MIDDLE },
    { "Medieval Isle", "med_isle.cty", 0, 1200, 976 },
    { "New Dulls", "ndulls.cty", 0, MIDDLE },
    { "Neat Map", "neatmap.cty", 0, MIDDLE },
    { "Radial", "radial.cty", 0, MIDDLE },
    { "Senri", "senri.cty", 0, MIDDLE },
    { "South Pacific", "southpac.cty", 0, MIDDLE },
    { "Splats", "splats.cty", 0, MIDDLE },
    { "Wet City", "wetcity.cty", 0, 1168, 752 },
    { "Yokohama", "yokohama.cty", 0, 944, 1360 },
    { "Dullsville", NULL, 1, MIDDLE },
    { "San Francisco", NULL, 2, MIDDLE },
    { "Hamburg", NULL, 3, MIDDLE },
    { "Bern", NULL, 4, MIDDLE },
    { "Tokyo", NULL, 5, MIDDLE },
    { "Detroit", NULL, 6, MIDDLE },
    { "Boston", NULL, 7, MIDDLE },
    { "Rio de Janeiro", NULL, 8, MIDDLE },
    { "New city", NULL, 0, MIDDLE }
};
const int live_nplaces = (int)(sizeof live_places / sizeof live_places[0]);

const char *const live_disasters[] = {
    "Monster", "Fire", "Flood", "Meltdown", "Tornado", "Earthquake"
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

/* They are in the city, and a city's file has some, so they are asked of the
 * core each time. */
static int
options_now(void)
{
    return (autoBudget != 0) | (GameAutoGoto() != 0) << 1 |
           (autoBulldoze != 0) << 2 | (NoDisasters == 0) << 3 |
           (UserSoundOn != 0) << 4 | (DoAnimation != 0) << 5 |
           (DoMessages != 0) << 6 | (DoNotices != 0) << 7;
}

/* A script's header sets every option, so a run that is to be compared with
 * one must make the same calls. They change no option. */
void
live_header(int priority, int speed, const int *options)
{
    int now = options_now(), i;

    GamePriority(priority);
    GameSpeed(speed);
    for (i = 0; i < LIVE_OPTIONS; i++)
        set_option(i, options != NULL ? options[i] : now >> i & 1);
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

    /* The chalk writes 5 pixels left of the pointer and 11 under it, its
     * picture's tip (w_tool.c, do_tool), so point with the tip. The first row
     * can't be reached so: there the line is 3 pixels lower. */
    if (editor_view->tool_state == chalkState) {
        x += 5;
        y -= arg % LIVE_TILES_Y == 0 ? 8 : 11;
    }
    EditorLook(arg / LIVE_TILES_Y * 16 + 8, arg % LIVE_TILES_Y * 16 + 8);
    if (kind == LIVE_DOWN)
        GameToolDown(0, x, y);
    else if (kind == LIVE_DRAG)
        GameToolDrag(x, y);
    else
        GameToolUp(x, y);
}

/* The chalk's lines for the display, which can interrupt this anywhere. So
 * what takes many stores is made in the one that isn't shown, and then that
 * one is. */
static Chalk *chalk;
static const Chalk *volatile chalk_shown;

void
live_chalk_room(Chalk *two)
{
    chalk = two;
}

const Chalk *
live_chalk(void)
{
    return chalk_shown;
}

static int inks;                     /* how many lines that is */
static int points;                   /* of the line that is being drawn */
/* It is a dot so far: 1 if that is the last stroke, 2 if it is another. */
static int dot;

/* All of them anew, which takes a few ms. */
static void
read_chalk(void)
{
    Chalk *c = chalk_shown == &chalk[0] ? &chalk[1] : &chalk[0];
    const Ink *ink;
    int x, y, kind;

    inks = 0;
    if (sim->overlay == NULL) {
        chalk_shown = NULL;
        return;
    }
    chalk_clear(c);
    for (ink = sim->overlay; ink != NULL; ink = ink->next) {
        int px = ink->points[0].x, py = ink->points[0].y, i;

        inks++;
        if (ink->length == 1)
            c->at[(px >> 4) * LIVE_TILES_Y + (py >> 4)] |= CK_DOT;
        for (i = 1; i < ink->length; i++) {
            int x0 = px >> 4, y0 = py >> 4;

            px += ink->points[i].x;
            py += ink->points[i].y;
            kind = chalk_step(x0, y0, px >> 4, py >> 4, &x, &y);
            c->at[x * LIVE_TILES_Y + y] |= kind;
        }
    }
    chalk_list(c);
    chalk_shown = c;
}

/* After the chalk or the eraser was used. A step of the chalk is only added to
 * what is shown. */
static void
follow_chalk(int kind)
{
    Chalk *c = chalk_shown == &chalk[1] ? &chalk[1] : &chalk[0];
    const Ink *ink, *last = NULL;
    int n = 0, x, y, added, x1, y1;

    for (ink = sim->overlay; ink != NULL; ink = ink->next) {
        last = ink;
        n++;
    }
    if (editor_view->tool_state == eraserState) {
        if (n != inks)
            read_chalk();
        return;
    }
    if (last == NULL)                /* a drag without a press */
        return;
    x1 = last->last_x >> 4;
    y1 = last->last_y >> 4;
    if (kind == LIVE_DOWN) {
        inks = n;
        points = 1;
        if (chalk_shown == NULL)
            chalk_clear(c);
        else if (c->at[x1 * LIVE_TILES_Y + y1] & CK_DOT) {
            dot = 0;                 /* another line's, which stays */
            return;
        }
        added = chalk_add(c, x1, y1, CK_DOT, 0);
        chalk_shown = c;
        dot = added ? 1 : 2;
        return;
    }
    if (last->length == points)
        return;
    points = last->length;
    n = chalk_step((last->last_x - last->points[points - 1].x) >> 4,
                   (last->last_y - last->points[points - 1].y) >> 4,
                   x1, y1, &x, &y);
    if (dot == 2 || !chalk_add(c, x, y, n, dot))
        read_chalk();
    dot = 0;
}

void
live_request(int kind, int arg)
{
    char path[LIVE_PATH];

    if (kind == LIVE_PLACE) {
        const LivePlace *p = &live_places[LIVE_PLACE_OF(arg)];

        if (p->file != NULL) {
            live_file(LIVE_PLACE_OF(arg), path);
            GameLoadCity(path);
        } else if (p->scenario == 0)
            GameNewCity(LIVE_LEVEL_OF(arg));
        else
            GameLoadScenario(p->scenario);
        read_chalk();
    } else if (kind == LIVE_PRIORITY)
        GamePriority(arg);
    else if (game_lost)
        return;
    else if (kind == LIVE_PAUSE) {
        if ((SimSpeed == 0) != (arg != 0))
            GameTogglePause();
    } else if (kind == LIVE_TOOL)
        GameSetTool(arg);
    else if (kind == LIVE_DOWN || kind == LIVE_DRAG || kind == LIVE_UP) {
        use_tool(kind, arg);
        if (editor_view->tool_state == chalkState ||
            editor_view->tool_state == eraserState)
            follow_chalk(kind);
    } else if (kind == LIVE_OPTION)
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
        case 1: MakeFire(); break;
        case 2: MakeFlood(); break;
        case 3: MakeMeltdown(); break;
        case 4: MakeTornado(); break;
        case 5: MakeEarthquake(); break;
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

int
live_ending(void)
{
    static int wins, lost;
    int how = game_lost && !lost ? LIVE_LOST : game_wins != wins ? LIVE_WON : 0;

    wins = game_wins;
    lost = game_lost;
    return how;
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
    to->priority = GamePriorityNow();
    to->options = options_now();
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
