/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README.
 *
 * Only this file calls the core while a city runs, and live_show, live_map,
 * live_areas and read_chalk only read it. What it does could be written as a test script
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

/* The chalk's lines for the display, which can interrupt this anywhere. So a
 * change is made in the one that isn't shown, and then that one is. */
static Chalk chalk[2];
static const Chalk *volatile chalk_shown;

const Chalk *
live_chalk(void)
{
    return chalk_shown;
}

/* Lists the stroke that begins at a tile with a step of this kind, if one
 * does. */
static void
strokes(Chalk *c, int x, int y, int kind)
{
    static const signed char dx[5] = { 0, 1, 1, 0, -1 };
    static const signed char dy[5] = { 0, 0, 1, 1, 1 };
    int way = kind == CK_RIGHT ? 1 : kind == CK_RIGHT_DOWN ? 2 :
              kind == CK_DOWN ? 3 : kind == CK_LEFT_DOWN ? 4 : 0;
    int by = dx[way] * LIVE_TILES_Y + dy[way], n = 1;
    const unsigned char *at = c->at + x * LIVE_TILES_Y + y;
    ChalkStroke *s;

    /* A step ends on the map, so what is after one always is. */
    if (way != 0) {
        int px = x - dx[way], py = y - dy[way];

        if (px >= 0 && px < LIVE_TILES_X && py >= 0 && (at[-by] & kind))
            return;                  /* it began before */
        while (at[n * by] & kind)
            n++;
    }
    if (c->nstrokes == CK_STROKES)
        return;
    s = &c->strokes[c->nstrokes++];
    s->x = (unsigned char)x;
    s->y = (unsigned char)y;
    s->kind = (unsigned char)kind;
    s->steps = (unsigned char)(way == 0 ? 0 : n);
}

static void
read_chalk(void)
{
    Chalk *c = chalk_shown == &chalk[0] ? &chalk[1] : &chalk[0];
    unsigned char *to = c->at;
    int x, y, kind;
    const Ink *ink;

    if (sim->overlay == NULL) {
        chalk_shown = NULL;
        return;
    }
    memset(to, 0, sizeof c->at);
    c->nstrokes = 0;
    for (ink = sim->overlay; ink != NULL; ink = ink->next) {
        int px = ink->points[0].x, py = ink->points[0].y, i;

        x = px >> 4;
        y = py >> 4;

        if (ink->length == 1)
            to[x * LIVE_TILES_Y + y] |= CK_DOT;
        for (i = 1; i < ink->length; i++) {
            int x0 = x, y0 = y;

            px += ink->points[i].x;
            py += ink->points[i].y;
            x = px >> 4;
            y = py >> 4;
            /* From the upper end, or the left one. */
            if (y == y0)
                to[(x < x0 ? x : x0) * LIVE_TILES_Y + y] |= CK_RIGHT;
            else if (x == x0)
                to[x * LIVE_TILES_Y + (y < y0 ? y : y0)] |= CK_DOWN;
            else if ((x > x0) == (y > y0))
                to[(x < x0 ? x : x0) * LIVE_TILES_Y + (y < y0 ? y : y0)] |=
                    CK_RIGHT_DOWN;
            else
                to[(x > x0 ? x : x0) * LIVE_TILES_Y + (y < y0 ? y : y0)] |=
                    CK_LEFT_DOWN;
        }
    }
    /* Most tiles have none, so 4 at a time. */
    for (x = 0; x < LIVE_TILES_X; x++, to += LIVE_TILES_Y)
        for (y = 0; y < LIVE_TILES_Y; y++) {
            if (y % 4 == 0 && *(const unsigned long *)(to + y) == 0) {
                y += 3;
                continue;
            }
            for (kind = to[y] ? CK_RIGHT : CK_DOT + 1; kind <= CK_DOT;
                 kind <<= 1)
                if (to[y] & kind)
                    strokes(c, x, y, kind);
        }
    chalk_shown = c;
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
            read_chalk();
    }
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
