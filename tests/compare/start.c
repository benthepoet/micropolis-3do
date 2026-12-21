/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Starting: sim.c's sim_init, s_init.c, and what they call that no other
 * file covers; and the rest of w_sound.c. */
#include <string.h>
#include "compare.h"
#include "state.h"

#define HIST 240                /* shorts in each history */

extern short *ref_ResHis, *ref_ComHis, *ref_IndHis;
extern short ref_ResHisMax, ref_ComHisMax, ref_IndHisMax;
extern short ref_Res2HisMax, ref_Com2HisMax, ref_Ind2HisMax;
extern short ref_Graph10Max, ref_Graph120Max;
extern short ref_RoadEffect, ref_PoliceEffect, ref_FireEffect;
extern short ref_CityScore, ref_MesNum, ref_PunishCnt;
extern long ref_CityPop, ref_LastCityTime, ref_LastCityYear;
extern long ref_LastCityMonth, ref_LastFunds, ref_LastR, ref_LastC;
extern long ref_LastI, ref_RoadFund, ref_PoliceFund, ref_FireFund;
extern int ref_OverRide, ref_PendingTool, ref_UpdateDelayed;
extern short ref_ValveFlag, ref_DisasterEvent, ref_TaxFlag;
extern short ref_SimSpeed, ref_SimMetaSpeed, ref_UserSoundOn, ref_Dozing;
extern short ref_CityTax, ref_GameLevel, ref_ScenarioID, ref_InitSimLoad;
extern short ref_autoGo, ref_autoBudget, ref_autoBulldoze, ref_flagBlink;
extern short ref_StartingYear, ref_NoDisasters, ref_HaveLastMessage;
extern short ref_MesX, ref_MesY, ref_EvalChanged, ref_ShakeNow;
extern short ref_MustUpdateOptions, ref_MustUpdateFunds;
extern long ref_CityTime, ref_TotalFunds, ref_LastMesTime;
extern unsigned char ref_tileSynch;
extern int ref_SoundInitialized, ref_StartupGameLevel, ref_sim_loops;
extern int ref_sim_skips, ref_sim_skip, ref_sim_paused, ref_heat_steps;
extern int ref_sim_paused_speed, ref_HistoryInitialized;
extern int ref_sim_timer_idle, ref_sim_timer_set, ref_earthquake_timer_set;
extern void *ref_sim_timer_token, *ref_earthquake_timer_token;
extern long ref_tk_events__vclock_usec;
extern int ref_tk_events__idle_count, cmp_idle_count, cmp_platform_inits;
extern char ref_w_keys__LastKeys[5];
extern float ref_roadPercent, ref_policePercent, ref_firePercent;
extern int ref_setUpMapProcs(void);

static short
any_short(void)
{
    return (short)state_random(-32768, 32767);
}

static long
any_long(void)
{
    return (long)cmp_random();
}

static void
histories(void)
{
    int x, low = state_random(0, 2) ? -40 : -32768;
    int high = low == -40 ? 3000 : 32767;

    for (x = 0; x < HIST; x++) {
        ref_ResHis[x] = (short)state_random(low, high);
        ref_ComHis[x] = (short)state_random(low, high);
        ref_IndHis[x] = (short)state_random(low, high);
    }
    /* The highest at an end of the part each loop reads, or just past. */
    if (state_random(0, 1)) {
        static const short edge[] = { 0, 118, 119, 120, 238, 239 };
        short *h = state_random(0, 2) ? ref_ComHis : ref_IndHis;

        h[edge[state_random(0, 5)]] = 32767;
        ref_ResHis[edge[state_random(0, 5)]] =
            (short)(state_random(0, 1) ? 32767 : -1);
    }
}

/* Everything a start sets, holding something else. */
static void
old_game(int k)
{
    int i;

    state_set(k % STATES);
    histories();
    for (i = 0; i < 5; i++)
        ref_w_keys__LastKeys[i] = (char)state_random(1, 126);
    ref_ResHisMax = any_short();
    ref_ComHisMax = any_short();
    ref_IndHisMax = any_short();
    ref_Res2HisMax = any_short();
    ref_Com2HisMax = any_short();
    ref_Ind2HisMax = any_short();
    ref_Graph10Max = any_short();
    ref_Graph120Max = any_short();
    ref_RoadEffect = any_short();
    ref_PoliceEffect = any_short();
    ref_FireEffect = any_short();
    ref_CityScore = any_short();
    ref_MesNum = any_short();
    ref_MessagePort = any_short();
    ref_PunishCnt = any_short();
    ref_CityPop = any_long();
    ref_LastCityTime = any_long();
    ref_LastCityYear = any_long();
    ref_LastCityMonth = any_long();
    ref_LastFunds = any_long();
    ref_LastR = any_long();
    ref_LastC = any_long();
    ref_LastI = any_long();
    ref_RoadFund = any_long();
    ref_PoliceFund = any_long();
    ref_FireFund = any_long();
    ref_OverRide = state_random(1, 9);
    ref_PendingTool = state_random(0, 18);
    ref_UpdateDelayed = 1;
    ref_ValveFlag = (short)state_random(0, 1);
    ref_DisasterEvent = any_short();
    ref_TaxFlag = (short)state_random(0, 1);
    ref_SimSpeed = (short)state_random(0, 3);
    ref_SimMetaSpeed = (short)state_random(0, 3);
    ref_UserSoundOn = (short)state_random(0, 1);
    ref_SoundInitialized = state_random(0, 1);
    ref_CityTax = (short)state_random(8, 20);
    ref_GameLevel = (short)state_random(0, 2);
    ref_ScenarioID = (short)state_random(1, 8);
    ref_InitSimLoad = (short)state_random(0, 1);
    ref_autoGo = ref_autoBudget = ref_autoBulldoze = 0;
    ref_flagBlink = -1;
    ref_StartingYear = (short)state_random(1950, 2000);
    ref_NoDisasters = 1;
    ref_HaveLastMessage = 1;
    ref_MesX = any_short();
    ref_MesY = any_short();
    ref_EvalChanged = 0;
    ref_ShakeNow = (short)state_random(0, 3);
    ref_MustUpdateOptions = (short)state_random(0, 1);
    ref_MustUpdateFunds = (short)state_random(0, 1);
    ref_CityTime = state_random(0, 100000);
    ref_TotalFunds = state_random(0, 1000000);
    ref_LastMesTime = any_long();
    ref_tileSynch = (unsigned char)state_random(0, 255);
    ref_StartupGameLevel = state_random(-1, 3);
    ref_sim_loops = state_random(1, 100000);
    ref_sim_skips = state_random(0, 5);
    ref_sim_skip = state_random(0, 5);
    ref_sim_paused = state_random(0, 1);
    ref_sim_paused_speed = state_random(0, 3);
    ref_heat_steps = state_random(0, 1);
    ref_roadPercent = ref_policePercent = ref_firePercent = 0.25f;
    /* No timer runs, and both idle queues are empty. */
    ref_sim_timer_token = ref_earthquake_timer_token = 0;
    ref_sim_timer_idle = ref_sim_timer_set = 0;
    ref_earthquake_timer_set = state_random(0, 1);
    ref_tk_events__idle_count = cmp_idle_count = 0;
    ref_tk_events__vclock_usec = state_random(0, 999999);
}

/* The views are linked for the call (screen.c), with 0 to 2 of each. */
#define START(name) \
extern int ref_##name(void); \
extern void name(void); \
static void \
run_##name(void) \
{ \
    int i; \
\
    sprites_start(); \
    screen_start(); \
    for (i = 0; i < 128; i++) { \
        old_game(i); \
        screen_views(); \
        cmp_sync(); \
        screen_attach(i % 3, i / 3 % 3); \
        ref_##name(); \
        name(); \
        screen_detach(); \
        screen_same(i, 0); \
        screen_idle("idle jobs", i, 0); \
        cmp_check("try", i, 0); \
    } \
}

START(ResetMapState)
START(ResetEditorState)
START(InitGame)
START(DoNewGame)
START(ResetLastKeys)
START(InitGraphMax)

/* A new game destroys the sprites: a few are made for each. */
extern Sprite *ref_NewSprite(char *, int, int, int);
extern Sprite *NewSprite(char *, int, int, int);
extern int ref_InitWillStuff(void);
extern void ref_DoUpdateHeads(void);
extern void InitWillStuff(void);

static void
some_sprites(int n)
{
    int i;

    for (i = 0; i < n; i++) {
        char *name = i % 3 ? "" : "named";

        ref_NewSprite(name, i % TYPES + 1, 0, 0);
        NewSprite(name, i % TYPES + 1, 0, 0);
    }
}

static void
run_InitWillStuff(void)
{
    int i;

    sim_start();
    screen_start();
    /* Closes sim_start's sync: until the next one, the original's calls
     * alone are setting up. */
    cmp_check("start", 0, 0);
    for (i = 0; i < 128; i++) {
        old_game(i);
        /* The heads often show what they will show again: only the resets
         * make the date, the funds and the demand be sent once more. */
        if (state_random(0, 1)) {
            short port = ref_MessagePort, mes = ref_MesNum;

            ref_MessagePort = ref_MesNum = 0;
            ref_DoUpdateHeads();
            ref_MessagePort = port;
            ref_MesNum = mes;
        }
        cmp_sync();             /* before the port is called */
        some_sprites(i % 5);
        screen_views();
        cmp_sync();
        screen_attach(i % 3, i / 3 % 3);
        ref_InitWillStuff();
        InitWillStuff();
        screen_detach();
        screen_same(i, 0);
        screen_idle("idle jobs", i, 0);
        cmp_check("try", i, 0);
    }
}

/* From the program's own start, then over an old game. The process's own
 * parts are made ready first: the graphs' pictures count as made, and the
 * map views' drawing functions are set, so neither shows as a change. */
extern int ref_sim_init(void);
extern void sim_init(void);
extern Sim *ref_MakeNewSim(void), *MakeNewSim(void);

static void
run_sim_init(void)
{
    int i;

    ref_sim = ref_MakeNewSim();
    sim = MakeNewSim();
    screen_start();
    ref_setUpMapProcs();
    for (i = 0; i < 12; i++) {
        ref_HistoryInitialized = 1;
        if (i > 0) {
            some_sprites(i % 5);
            old_game(i);
        }
        screen_views();
        cmp_platform_inits = 0;
        cmp_sync();
        screen_attach(i % 3, i / 3 % 3);
        ref_sim_init();
        sim_init();
        screen_detach();
        screen_same(i, 0);
        screen_idle("idle jobs", i, 0);
        cmp_result("platform started", i, 0, 1, cmp_platform_inits);
        cmp_check("start", i, 0);
    }
}

/* Every mix of sound on, sound started and the bulldozer's sound going. */
#define SOUND(name) \
extern int ref_##name(void); \
extern void name(void); \
static void \
run_##name(void) \
{ \
    int i; \
\
    for (i = 0; i < 8; i++) { \
        ref_UserSoundOn = (short)(i & 1); \
        ref_SoundInitialized = i >> 1 & 1; \
        ref_Dozing = (short)(i >> 2); \
        cmp_sync(); \
        ref_##name(); \
        name(); \
        cmp_check("mix", i, 0); \
    } \
}

SOUND(ShutDownSound)
SOUND(StartBulldozer)
SOUND(StopBulldozer)
SOUND(SoundOff)

extern int ref_DoStartSound(char *, char *), ref_DoStopSound(char *);
extern void DoStartSound(char *, char *), DoStopSound(char *);
static char *const names[] = { "edit", "1", "", "Siren -volume 25" };

static void
run_DoStartSound(void)
{
    int i;

    for (i = 0; i < 16; i++) {
        cmp_sync();
        ref_DoStartSound(names[i % 4], names[i / 4]);
        DoStartSound(names[i % 4], names[i / 4]);
        cmp_check("sound", i, 0);
    }
}

static void
run_DoStopSound(void)
{
    int i;

    for (i = 0; i < 4; i++) {
        cmp_sync();
        ref_DoStopSound(names[i]);
        DoStopSound(names[i]);
        cmp_check("sound", i, 0);
    }
}

#define CASE(name) { #name, run_##name }

const CmpCase cases_start[] = {
    CASE(sim_init),
    CASE(InitWillStuff),
    CASE(ResetMapState),
    CASE(ResetEditorState),
    CASE(InitGame),
    CASE(DoNewGame),
    CASE(ResetLastKeys),
    CASE(InitGraphMax),
    CASE(ShutDownSound),
    CASE(StartBulldozer),
    CASE(StopBulldozer),
    CASE(SoundOff),
    CASE(DoStartSound),
    CASE(DoStopSound),
    { 0, 0 }
};
