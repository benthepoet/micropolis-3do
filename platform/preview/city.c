/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README.
 *
 * Stands in for the parts of the game that aren't ported yet: loading a
 * city (s_fileio.c, loadFile; s_init.c, InitWillStuff and InitGraphMax)
 * and the loop around a frame (sim.c, sim_loop). The frame itself is the
 * port's: SimFrame and MoveObjects, as sim_loop calls them. Two settings
 * differ from the file: the city always runs at the fastest speed, and
 * the budget starts automatic, since the preview has no budget window to
 * wait on. */
#include <string.h>

#include "../../core/sim.h"
#include "../../core/platform_api.h"
#include "city.h"

#define HISTORY_SHORTS 1560

static CityFacts facts;

static int
word(const unsigned char *data, long i)
{
    return (short)((data[i * 2] << 8) | data[i * 2 + 1]);
}

/* The preview is silent. A monster's roar still draws its speed
 * (core/platform_api.h). */
void
UIInitializeSound(void)
{
}

void
UIMakeSound(const char *channel, const char *id)
{
    (void)channel;
    if (strstr(id, "[MonsterSpeed]"))
        Rand(40);
}

/* The screen doesn't shake. Fire bombs come only in a scenario, and the
 * preview plays none. */
void
UIEarthQuake(void)
{
}

void
DropFireBombs(void)
{
}

/* The preview has no windows for the date, demand, budget, evaluation or
 * messages, so it shows none of them. */
void
UISetDate(const char *text, int month, int year)
{
    (void)text;
    (void)month;
    (void)year;
}

void
UISetDemand(int r, int c, int i)
{
    (void)r;
    (void)c;
    (void)i;
}

void
UISetOptions(int a, int b, int c, int d, int e, int f, int g, int h)
{
    (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h;
}

void
UIUpdateBudget(void)
{
}

void
UIShowBudgetAndWait(void)
{
}

void
UISetBudget(const char *flow, const char *previous, const char *current,
            const char *collected, int tax)
{
    (void)flow;
    (void)previous;
    (void)current;
    (void)collected;
    (void)tax;
}

void
UISetBudgetValues(const char *roadGot, const char *roadWant, int road,
                  const char *policeGot, const char *policeWant, int police,
                  const char *fireGot, const char *fireWant, int fire)
{
    (void)roadGot; (void)roadWant; (void)road;
    (void)policeGot; (void)policeWant; (void)police;
    (void)fireGot; (void)fireWant; (void)fire;
}

void
UIDidTool(const char *name, const void *view, int x, int y)
{
    (void)name;
    (void)view;
    (void)x;
    (void)y;
}

void
UIShowZoneStatus(const char *str, const char *s0, const char *s1,
                 const char *s2, const char *s3, const char *s4, int x, int y)
{
    (void)str;
    (void)s0;
    (void)s1;
    (void)s2;
    (void)s3;
    (void)s4;
    (void)x;
    (void)y;
}

void
UISetToolState(const void *view, int state)
{
    (void)view;
    (void)state;
}

/* The preview has no tools: these are never reached, but the rest of
 * w_tool.c needs them to link. They do the original's work, so they can
 * stay when the tools arrive. */
void
UIMakeSoundOn(const void *view, const char *channel, const char *id)
{
    (void)view;
    (void)channel;
    (void)id;
}

void
DoPendTool(const void *view, int tool, int x, int y)
{
    (void)view;
    (void)tool;
    (void)x;
    (void)y;
}

/* As ViewToPixelCoords, for a view that shows the whole map. The tools
 * screen must add the original's other clamps (w_x.c:133-145): to the
 * tiles the view shows (tile_x, tile_y, tile_width, tile_height), and to
 * tool_x_const and tool_y_const when they are not -1. InkAdd below also
 * leaves out AddInk's redraw of the views a line crosses, which is
 * drawing. */
void
ViewPixel(const void *view, int x, int y, int *outx, int *outy)
{
    const SimView *v = (const SimView *)view;

    x = v->pan_x - ((v->w_width >> 1) - x);
    y = v->pan_y - ((v->w_height >> 1) - y);
    if (x < 0) x = 0;
    if (x >= (WORLD_X << 4)) x = (WORLD_X << 4) - 1;
    if (y < 0) y = 0;
    if (y >= (WORLD_Y << 4)) y = (WORLD_Y << 4) - 1;
    *outx = x;
    *outy = y;
}

void
ViewRedraw(const void *view)
{
    (void)view;
}

/* The original's NewInk, StartInk, AddInk and FreeInk (w_x.c). Where
 * AddInk calls realloc, a line grows by a new block and a copy. */
static Ink *old_ink;

Ink *
InkStart(int x, int y)
{
    Ink *ink;

    if (old_ink) {
        ink = old_ink;
        old_ink = old_ink->next;
    } else {
        ink = (Ink *)MemAlloc(sizeof(Ink));
        ink->maxlength = 32;
        ink->points = (XPoint *)MemAlloc(32 * sizeof(XPoint));
    }
    ink->color = COLOR_WHITE;
    ink->next = NULL;
    ink->length = 1;
    ink->left = ink->right = ink->last_x = x;
    ink->top = ink->bottom = ink->last_y = y;
    ink->points[0].x = (short)x;
    ink->points[0].y = (short)y;
    return ink;
}

void
InkAdd(Ink *ink, int x, int y)
{
    int dx = x - ink->last_x;
    int dy = y - ink->last_y;

    if ((dx != 0) || (dy != 0)) {
        if (ink->length >= ink->maxlength) {
            XPoint *points = (XPoint *)MemAlloc((ink->maxlength + 32) *
                                                (int)sizeof(XPoint));

            memcpy(points, ink->points, ink->length * sizeof(XPoint));
            MemFree(ink->points);
            ink->points = points;
            ink->maxlength += 32;
        }
        ink->points[ink->length].x = (short)dx;
        ink->points[ink->length].y = (short)dy;
        ink->length++;
        if (x < ink->left)
            ink->left = x;
        if (x > ink->right)
            ink->right = x;
        if (y < ink->top)
            ink->top = y;
        if (y > ink->bottom)
            ink->bottom = y;
        ink->last_x = x;
        ink->last_y = y;
    }
}

void
InkErase(Ink *ink)
{
    ink->next = old_ink;
    old_ink = ink;
}

void
DrawGraphs(void)
{
}

void
UISetEvaluation(const char *changed, const char *score, const char *ps0,
                const char *ps1, const char *ps2, const char *ps3,
                const char *pv0, const char *pv1, const char *pv2,
                const char *pv3, const char *pop, const char *delta,
                const char *assessed_dollars, const char *cityclass,
                const char *citylevel, const char *goodyes,
                const char *goodno, const char *title)
{
    (void)changed; (void)score; (void)ps0; (void)ps1; (void)ps2; (void)ps3;
    (void)pv0; (void)pv1; (void)pv2; (void)pv3; (void)pop; (void)delta;
    (void)assessed_dollars; (void)cityclass; (void)citylevel;
    (void)goodyes; (void)goodno; (void)title;
}

void
UIPopUpMessage(const char *text)
{
    (void)text;
}

void
UISetMessage(const char *text)
{
    (void)text;
}

void
UIAutoGoto(int x, int y)
{
    (void)x;
    (void)y;
}

void
UIShowPicture(int id)
{
    (void)id;
}

void
UILoseGame(void)
{
}

void
UIWinGame(void)
{
}

void
DebugPrint(const char *text)
{
    (void)text;
}

/* The string files the platform hands over (city_strings). Others are
 * empty. */
static struct {
    long id, size;
    char *data;
} strings[4];

void
city_strings(long id, char *data, long size)
{
    int i;

    for (i = 0; i < 4; i++)
        if (strings[i].data == NULL || strings[i].id == id) {
            strings[i].id = id;
            strings[i].data = data;
            strings[i].size = size;
            return;
        }
}

char *
StringData(long id, long *size)
{
    static char none[1];
    int i;

    for (i = 0; i < 4; i++)
        if (strings[i].data != NULL && strings[i].id == id) {
            *size = strings[i].size;
            return strings[i].data;
        }
    *size = 0;
    return none;
}

void
UISetSpeed(int speed)
{
    (void)speed;
}

void
UISetGameLevel(int level)
{
    (void)level;
}

void
UISetCityName(const char *name)
{
    (void)name;
}

void
UISetFunds(const char *text)
{
    (void)text;
}

/* The preview runs its own steps, not the original's timer, so nothing
 * here queues or cancels a job yet. */
void
ClockNow(long *sec, long *usec)
{
    *sec = 1000000000L;
    *usec = 0;
}

/* The preview starts a city its own way (will_stuff) and has no other
 * sounds, so nothing below is reached. A game that calls the core's
 * sim_init and InitWillStuff must do what core/platform_api.h says. */
void
UIPlayNewCity(void)
{
}

void
UIReallyStartGame(void)
{
}

void
UIStartLoad(void)
{
}

void
UIDidLoadScenario(void)
{
}

void
UIDidLoadCity(void)
{
}

void
UISaveCityAs(void)
{
}

void
UIDidSaveCity(void)
{
}

void
UIDidGenerateNewCity(void)
{
}

void
UIStartScenario(int scenario)
{
    (void)scenario;
}

void
UIDidntLoadCity(const char *msg)
{
    (void)msg;
}

void
UIDidntSaveCity(const char *msg)
{
    (void)msg;
}

/* The preview reads its city itself: no file ever opens. */
char *ResourceDir;

void *
FileOpen(const char *name, const char *mode)
{
    (void)name;
    (void)mode;
    return NULL;
}

int
FileClose(void *f)
{
    (void)f;
    return 0;
}

long
FileSize(void *f)
{
    (void)f;
    return 0;
}

int
FileRead(void *buf, int size, int len, void *f)
{
    (void)buf;
    (void)size;
    (void)len;
    (void)f;
    return 0;
}

int
FileWrite(const void *buf, int size, int len, void *f)
{
    (void)buf;
    (void)size;
    (void)len;
    (void)f;
    return 0;
}

const char *
FileError(void)
{
    return "";
}

void
UIShutDownSound(void)
{
}

void
UIStartSound(const char *channel, const char *id)
{
    (void)channel;
    (void)id;
}

void
UIStopSound(const char *id)
{
    (void)id;
}

void
UISoundOff(void)
{
}

void
UINewGame(void)
{
    InitGame();
    Kick();
    UpdateMaps();
    Kick();
}

void
PlatformInit(void)
{
}

/* The preview draws the city itself and never calls the core's screen
 * update (sim_update), so these have nothing to do. A game that does must
 * give them their jobs (core/platform_api.h). */
void
ViewRedrawCancel(const void *view)
{
    (void)view;
}

void
ViewInit(SimView *view, int class, int w, int h)
{
    (void)class;
    view->w_width = w;
    view->w_height = h;
}

void
DrawEditor(const void *view, int redraw, int dx, int dy)
{
    (void)view;
    (void)redraw;
    (void)dx;
    (void)dy;
}

void
DrawMap(const void *view, int redraw, int dx, int dy)
{
    (void)view;
    (void)redraw;
    (void)dx;
    (void)dy;
}

void
ShowFrame(void)
{
}

void
UISetMapState(const void *view, int state)
{
    (void)view;
    (void)state;
}

void
ClockIdle(int job)
{
    (void)job;
}

void
ClockIdleCancel(int job)
{
    (void)job;
}

int
ClockTimer(long usec, int job)
{
    (void)usec;
    (void)job;
    return 1;
}

void
ClockCancel(int token)
{
    (void)token;
}

void
city_init(void)
{
    initMapArrays();
    sim = MakeNewSim();
    StartingYear = 1900;
}

static void
count_people(void)
{
    /* As s_eval.c's DoPopNum. */
    facts.people = ((long)ResPop + ComPop * 8L + IndPop * 8L) * 20L;
    facts.year = (int)(CityTime / 48) + StartingYear;
    facts.month = (int)(CityTime % 48) >> 2;
}

/* As w_graph.c's InitGraphMax. */
static void
graph_max(void)
{
    int x;

    ResHisMax = 0;
    ComHisMax = 0;
    IndHisMax = 0;
    for (x = 118; x >= 0; x--) {
        if (ResHis[x] > ResHisMax) ResHisMax = ResHis[x];
        if (ComHis[x] > ComHisMax) ComHisMax = ComHis[x];
        if (IndHis[x] > IndHisMax) IndHisMax = IndHis[x];
        if (ResHis[x] < 0) ResHis[x] = 0;
        if (ComHis[x] < 0) ComHis[x] = 0;
        if (IndHis[x] < 0) IndHis[x] = 0;
    }
    Graph10Max = ResHisMax;
    if (ComHisMax > Graph10Max) Graph10Max = ComHisMax;
    if (IndHisMax > Graph10Max) Graph10Max = IndHisMax;

    Res2HisMax = 0;
    Com2HisMax = 0;
    Ind2HisMax = 0;
    for (x = 238; x >= 120; x--) {
        if (ResHis[x] > Res2HisMax) Res2HisMax = ResHis[x];
        if (ComHis[x] > Com2HisMax) Com2HisMax = ComHis[x];
        if (IndHis[x] > Ind2HisMax) Ind2HisMax = IndHis[x];
        if (ResHis[x] < 0) ResHis[x] = 0;
        if (ComHis[x] < 0) ComHis[x] = 0;
        if (IndHis[x] < 0) IndHis[x] = 0;
    }
    Graph120Max = Res2HisMax;
    if (Com2HisMax > Graph120Max) Graph120Max = Com2HisMax;
    if (Ind2HisMax > Graph120Max) Graph120Max = Ind2HisMax;
}

/* As s_init.c's InitWillStuff, without what only the interface uses
 * (ResetLastKeys, DoNewGame, DoUpdateHeads, OverRide, PendingTool). */
static void
will_stuff(void)
{
    int x, y;

    RandomlySeedRand();
    graph_max();
    RoadEffect = 32;
    PoliceEffect = 1000;
    FireEffect = 1000;
    CityScore = 500;
    CityPop = -1;
    LastCityTime = -1;
    LastCityYear = -1;
    LastCityMonth = -1;
    LastFunds = -1;
    LastR = LastC = LastI = -999999;
    MesNum = 0;
    MessagePort = 0;
    RoadFund = 0;
    PoliceFund = 0;
    FireFund = 0;
    UpdateDelayed = 0;
    ValveFlag = 1;
    DestroyAllSprites();
    DisasterEvent = 0;
    TaxFlag = 0;
    for (x = 0; x < HWLDX; x++)
        for (y = 0; y < HWLDY; y++) {
            PopDensity[x][y] = 0;
            TrfDensity[x][y] = 0;
            PollutionMem[x][y] = 0;
            LandValueMem[x][y] = 0;
            CrimeMem[x][y] = 0;
        }
    for (x = 0; x < QWX; x++)
        for (y = 0; y < QWY; y++)
            TerrainMem[x][y] = 0;
    for (x = 0; x < SmX; x++)
        for (y = 0; y < SmY; y++) {
            RateOGMem[x][y] = 0;
            FireRate[x][y] = 0;
            ComRate[x][y] = 0;
            PoliceMap[x][y] = 0;
            PoliceMapEffect[x][y] = 0;
        }
}

static void
words(short *to, const unsigned char *data, long from, long n)
{
    long i;

    for (i = 0; i < n; i++)
        to[i] = (short)word(data, from + i);
}

/* As s_fileio.c's loadFile. The file's funding percents aren't read:
 * InitFundingLevel sets them to 1.0 straight after (docs/FLOATS.md,
 * finding 4). */
void
city_load(const unsigned char *data)
{
    long at = 0;
    int x;

    words(ResHis, data, at, HISTLEN / 2);
    words(ComHis, data, at += HISTLEN / 2, HISTLEN / 2);
    words(IndHis, data, at += HISTLEN / 2, HISTLEN / 2);
    words(CrimeHis, data, at += HISTLEN / 2, HISTLEN / 2);
    words(PollutionHis, data, at += HISTLEN / 2, HISTLEN / 2);
    words(MoneyHis, data, at += HISTLEN / 2, HISTLEN / 2);
    words(MiscHis, data, at += HISTLEN / 2, MISCHISTLEN / 2);
    for (x = 0; x < WORLD_X; x++)
        words(Map[x], data, HISTORY_SHORTS + x * (long)WORLD_Y, WORLD_Y);

    SetFunds((int)(((unsigned long)(unsigned short)MiscHis[50] << 16) |
                   (unsigned short)MiscHis[51]));
    CityTime = (QUAD)(((unsigned long)(unsigned short)MiscHis[8] << 16) |
                      (unsigned short)MiscHis[9]);
    autoBulldoze = MiscHis[52];
    autoBudget = 1;
    autoGo = MiscHis[54];
    UserSoundOn = MiscHis[55];
    CityTax = MiscHis[56];
    ChangeCensus();
    MustUpdateOptions = 1;
    if (CityTime < 0)
        CityTime = 0;
    if ((CityTax > 20) || (CityTax < 0))
        CityTax = 7;
    setSpeed(3);
    setSkips(0);
    InitFundingLevel();
    will_stuff();
    ScenarioID = 0;
    InitSimLoad = 1;
    DoInitialEval = 0;
    DoSimInit();
    count_people();
}

/* One pass of sim.c's sim_loop, and the tiles' animation as the editor
 * view does it (w_editor.c, DoUpdateEditor). */
void
city_step(void)
{
    /* Out of money, the city turns its automatic budget off and pauses for
     * the budget window (w_budget.c, DoBudgetNow). Left alone, that window
     * cancels itself and resumes the city (micropolis.tcl,
     * StartBudgetTimer). Here it does so at once. */
    if (sim_paused)
        Resume();
    SimFrame();
    MoveObjects();
    animateTiles();
    /* The census is whole after phase 9 (s_sim.c, Simulate). */
    if ((Fcycle & 15) == 9)
        count_people();
}

/* The sprites that show, with their place on the map as DrawSprite works
 * it out (w_sprite.c), without the view. */
int
city_sprites(CitySprite *out, int max)
{
    SimSprite *s;
    int n = 0;

    for (s = sim->sprite; s != NULL && n < max; s = s->next) {
        if (s->frame == 0)
            continue;
        out[n].x = s->x + s->x_offset;
        out[n].y = s->y + s->y_offset;
        out[n].type = s->type;
        out[n].frame = s->frame;
        n++;
    }
    return n;
}

const unsigned short *
city_map(void)
{
    return (const unsigned short *)Map[0];
}

void
city_facts(CityFacts *f)
{
    *f = facts;
}

static unsigned long
add(unsigned long h, int v)
{
    h = ((h ^ (unsigned long)((v >> 8) & 255)) * 16777619UL) & 0xffffffffUL;
    return ((h ^ (unsigned long)(v & 255)) * 16777619UL) & 0xffffffffUL;
}

/* 32-bit FNV-1a over the map, the overlays and the counts. */
unsigned long
city_checksum(void)
{
    unsigned long h = 2166136261UL;
    int x, y;

    for (x = 0; x < WORLD_X; x++)
        for (y = 0; y < WORLD_Y; y++)
            h = add(h, Map[x][y]);
    for (x = 0; x < HWLDX; x++)
        for (y = 0; y < HWLDY; y++) {
            h = add(h, PopDensity[x][y]);
            h = add(h, TrfDensity[x][y]);
            h = add(h, PollutionMem[x][y]);
            h = add(h, LandValueMem[x][y]);
            h = add(h, CrimeMem[x][y]);
        }
    h = add(h, ResPop);
    h = add(h, ComPop);
    h = add(h, IndPop);
    h = add(h, CrimeAverage);
    h = add(h, Rand16());
    return h;
}
