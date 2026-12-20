/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README.
 *
 * Stands in for the parts of the game that aren't ported yet: loading a
 * city (s_fileio.c, loadFile; s_init.c, InitWillStuff), starting it
 * (s_sim.c, SimLoadInit and DoSimInit) and the order of a frame's work
 * (s_sim.c, Simulate). It goes when they arrive. Left out: demand
 * (SetValves), the yearly budget and evaluation, messages, disasters and
 * moving sprites. So demand stays as the city file has it. */
#include <string.h>

#include "../../core/sim.h"
#include "../../core/platform_api.h"
#include "city.h"

#define HISTORY_SHORTS 1560

static unsigned short misc[MISCHISTLEN / 2];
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

/* The preview's timetable has no disasters, so these aren't reached. */
void
UIEarthQuake(void)
{
}

void
DropFireBombs(void)
{
}

/* The preview's timetable sends no messages, keeps no heads and collects
 * no tax and makes no evaluation, so these aren't reached. */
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

/* No string files on the preview disc: an empty one. */
char *
StringData(long id, long *size)
{
    static char none[1];

    (void)id;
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
clear(void)
{
    int x, y;

    DestroyAllSprites();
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
count_people(void)
{
    /* As s_eval.c's DoPopNum. */
    facts.people = ((long)ResPop + ComPop * 8L + IndPop * 8L) * 20L;
    facts.year = (int)(CityTime / 48) + StartingYear;
    facts.month = (int)(CityTime % 48) >> 2;
}

void
city_load(const unsigned char *data)
{
    int x, y, i;

    clear();
    for (x = 0; x < WORLD_X; x++)
        for (y = 0; y < WORLD_Y; y++)
            Map[x][y] = (short)word(data, HISTORY_SHORTS + x * (long)WORLD_Y + y);
    for (i = 0; i < MISCHISTLEN / 2; i++)
        misc[i] = (unsigned short)word(data, HISTORY_SHORTS - MISCHISTLEN / 2 + i);

    CityTime = (QUAD)(((unsigned long)misc[8] << 16) | misc[9]);
    if (CityTime < 0)
        CityTime = 0;
    RValve = (short)misc[5];
    CValve = (short)misc[6];
    IValve = (short)misc[7];
    CrimeRamp = (short)misc[10];
    PolluteRamp = (short)misc[11];
    LVAverage = (short)misc[12];
    CrimeAverage = (short)misc[13];
    PolluteAverage = (short)misc[14];
    GameLevel = (short)misc[15];
    if (GameLevel > 2 || GameLevel < 0)
        GameLevel = 0;
    RoadEffect = 32;
    PoliceEffect = 1000;
    FireEffect = 1000;
    NeedHosp = 0;
    NeedChurch = 0;
    FloodCnt = 0;
    ShakeNow = 0;
    SimSpeed = 3;
    Fcycle = 0;
    Scycle = 0;
    RandomlySeedRand();

    for (i = 0; i < PWRMAPSIZE; i++)
        PowerMap[i] = ~0;
    DoNilPower();
    ClearCensus();
    MapScan(0, WORLD_X);
    count_people();
    DoPowerScan();
    NewPower = 1;
    PTLScan();
    CrimeScan();
    PopDenScan();
    FireAnalysis();
    TotalPop = 1;
}

/* Simulate's timetable at the fastest speed. */
void
city_step(void)
{
    int phase;

    if (++Fcycle > 1023)
        Fcycle = 0;
    phase = Fcycle & 15;
    if (phase == 0) {
        if (++Scycle > 1023)
            Scycle = 0;
        CityTime++;
        ClearCensus();
    } else if (phase <= 8) {
        MapScan((phase - 1) * WORLD_X / 8, phase * WORLD_X / 8);
    } else if (phase == 9) {
        count_people();
    } else if (phase == 10) {
        if (Scycle % 5 == 0)
            DecROGMem();
        DecTrafficMem();
    } else if (phase == 11) {
        if (Scycle % 5 == 0) {
            DoPowerScan();
            NewPower = 1;
        }
    } else if (phase == 12) {
        if (Scycle % 17 == 0)
            PTLScan();
    } else if (phase == 13) {
        if (Scycle % 18 == 0)
            CrimeScan();
    } else if (phase == 14) {
        if (Scycle % 19 == 0)
            PopDenScan();
    } else if (Scycle % 20 == 0) {
        FireAnalysis();
    }
    animateTiles();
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
