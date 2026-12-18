/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Messages (s_msg.c) and the string tables (w_resrc.c's GetIndString). */
#include <stdio.h>
#include <string.h>
#include "compare.h"
#include "state.h"

extern short ref_ScenarioID, ref_ScoreType, ref_ScoreWait;
extern short ref_ResZPop, ref_ComZPop, ref_IndZPop, ref_TotalZPop;
extern short ref_CoalPop, ref_NuclearPop, ref_PortPop, ref_APortPop;
extern short ref_RoadTotal, ref_RailTotal, ref_StadiumPop;
extern short ref_ResPop, ref_ComPop, ref_IndPop, ref_TotalPop;
extern short ref_ResCap, ref_ComCap, ref_IndCap;
extern short ref_unPwrdZCnt, ref_PwrdZCnt;
extern short ref_CrimeAverage, ref_PolluteAverage, ref_TrafficAverage;
extern short ref_PolicePop, ref_FireStPop, ref_CityTax;
extern short ref_RoadEffect, ref_PoliceEffect, ref_FireEffect;
extern short ref_CityClass, ref_CityScore;
extern long ref_CityTime, ref_LastCityPop, ref_LastMesTime;
extern short ref_LastCategory, ref_LastPicNum, ref_autoGo;
extern short ref_HaveLastMessage, ref_MesNum, ref_MesX, ref_MesY;
extern short ref_MessagePort, ref_UserSoundOn;
extern int ref_SoundInitialized;
extern int ref_sim_paused, ref_sim_paused_speed;
extern short ref_SimSpeed, ref_SimMetaSpeed;
extern char ref_LastMessage[256];
extern char *ref_ResourceDir;
extern long ref_tk_events__vclock_sec, ref_tk_events__vclock_usec;

extern char **ref_GetResource(char *, long);
extern char *StringData(long, long *);
extern void cmp_strings_forget(void);

#define NOARGS(name) extern int ref_##name(void); extern void name(void);
NOARGS(SendMessages) NOARGS(CheckGrowth) NOARGS(doMessage)
NOARGS(DoLoseGame) NOARGS(DoWinGame)
extern int ref_DoScenarioScore(int);
extern void DoScenarioScore(int);
extern int ref_DoAutoGoto(short, short, char *);
extern void DoAutoGoto(short, short, char *);
extern int ref_SetMessageField(char *);
extern void SetMessageField(char *);
extern int ref_DoShowPicture(short);
extern void DoShowPicture(short);
extern int ref_GetIndString(char *, int, short);
extern void GetIndString(char *, int, short);

/* The four files and their lines (res/stri.*). */
#define FILES 4
static const int ids[FILES] = { 202, 219, 301, 356 };
static const short lines[FILES] = { 20, 27, 64, 19 };

static char resdir[] = CITY_DIR "/../res";

/* Both sides read the files, as the platform will have before the core
 * asks for a line (tests/harness/compare/README.md). */
static void
load_strings(void)
{
    int f;

    cmp_strings_forget();
    ref_ResourceDir = resdir;
    cmp_sync();
    for (f = 0; f < FILES; f++) {
        long size;

        ref_GetResource("stri", ids[f]);
        StringData(ids[f], &size);
    }
}

static void
same_text(const char *what, long a, const char *ref, const char *port)
{
    int i;

    for (i = 0; ref[i] && i < 255; i++)
        cmp_result(what, a, i, ref[i], port[i]);
    cmp_result(what, a, i, ref[i], port[i]);
}

/* Every line of every file, the files in three orders, so that tables are
 * made both first and after others. */
static void
run_GetIndString(void)
{
    char a[256], b[256];
    int round, k, f;
    short n;

    state_start();
    load_strings();
    for (round = 0; round < 3; round++)
        for (k = 0; k < FILES; k++) {
            f = (k * 3 + round) % FILES;
            for (n = 1; n <= lines[f]; n++) {
                short m = round == 1 ? (short)(lines[f] + 1 - n) : n;

                cmp_sync();
                ref_GetIndString(a, ids[f], m);
                GetIndString(b, ids[f], m);
                same_text("file, line", ids[f] * 100L + m, a, b);
                cmp_check("file, line", ids[f], m);
            }
        }
}

/* A number near an edge: below it, on it, or above it. */
static int
near(int edge)
{
    return edge + state_random(-2, 2);
}

/* What a message can depend on. The populations sit near the edges that
 * SendMessages and CheckGrowth test. */
static void
message_state(int i)
{
    int total = state_random(1, 120);

    ref_ScenarioID = (short)state_random(0, 1) * (short)state_random(1, 8);
    ref_ScoreType = (short)state_random(0, 9);
    ref_ScoreWait = (short)state_random(0, 2);
    ref_ResZPop = (short)state_random(0, 400);
    ref_ComZPop = (short)state_random(0, 200);
    ref_IndZPop = (short)state_random(0, 200);
    ref_TotalZPop = (short)state_random(0, 800);
    ref_CoalPop = (short)(state_random(0, 1) * state_random(1, 5));
    ref_NuclearPop = (short)(state_random(0, 1) * state_random(1, 3));
    ref_RoadTotal = (short)state_random(0, 2000);
    ref_RailTotal = (short)state_random(0, 300);
    ref_ResPop = (short)(state_random(0, 1) ? near(500) : state_random(0, 30000));
    ref_ComPop = (short)(state_random(0, 1) ? near(100) : state_random(0, 6000));
    ref_IndPop = (short)(state_random(0, 1) ? near(70) : state_random(0, 6000));
    ref_TotalPop = (short)(state_random(0, 1) ? near(60) : state_random(0, 1000));
    ref_StadiumPop = (short)state_random(0, 1);
    ref_PortPop = (short)state_random(0, 1);
    ref_APortPop = (short)state_random(0, 1);
    ref_ResCap = (short)state_random(0, 1);
    ref_ComCap = (short)state_random(0, 1);
    ref_IndCap = (short)state_random(0, 1);
    /* Powered over all near 0.7, where float and double disagree (7 of
     * 10 is under .7 as a float). */
    ref_PwrdZCnt = (short)(state_random(0, 1) ? total * 7 / 10 +
                           state_random(-1, 1) : state_random(0, total));
    if (ref_PwrdZCnt < 0)
        ref_PwrdZCnt = 0;
    ref_unPwrdZCnt = (short)(total - ref_PwrdZCnt);
    if (state_random(0, 7) == 0)
        ref_PwrdZCnt = ref_unPwrdZCnt = 0;
    ref_PolluteAverage = (short)near(60);
    ref_CrimeAverage = (short)(state_random(0, 1) ? near(100) : near(60));
    ref_TrafficAverage = (short)(state_random(0, 1) ? near(60) : near(80));
    ref_FireStPop = (short)state_random(0, 1);
    ref_PolicePop = (short)state_random(0, 1);
    ref_CityTax = (short)near(12);
    ref_RoadEffect = (short)near(20);
    ref_FireEffect = (short)near(700);
    ref_PoliceEffect = (short)near(700);
    ref_CityClass = (short)state_random(0, 5);
    ref_CityScore = (short)near(500);
    ref_CityTime = state_random(0, 1) ? i : state_random(0, 99999);
    ref_LastCityPop = state_random(0, 3) ? state_random(0, 600000) : 0;
    ref_LastCategory = (short)state_random(34, 39);
    ref_LastPicNum = (short)state_random(-45, -9);
    ref_MessagePort = (short)(state_random(0, 1) * state_random(-45, 20));
    ref_MesX = (short)state_random(-1, WORLD_X);
    ref_MesY = (short)state_random(-1, WORLD_Y);
    ref_sim_paused = state_random(0, 1);
    ref_sim_paused_speed = state_random(0, 3);
    ref_SimSpeed = (short)state_random(0, 3);
    ref_SimMetaSpeed = (short)state_random(0, 3);
}

static void
run_SendMessages(void)
{
    int i;

    state_start();
    for (i = 0; i < 6400; i++) {
        message_state(i);
        /* The edges themselves: each count equal to its share of all
         * zones, and powered zones exactly 7 tenths of them. */
        if (i % 3 == 0) {
            int tenth = state_random(1, 12);
            int r = state_random(1, 100);

            /* SendMessages adds them up itself: here a quarter of the sum
             * is exactly the residential count. */
            ref_ResZPop = (short)r;
            ref_ComZPop = (short)state_random(0, 3 * r);
            ref_IndZPop = (short)(3 * r - ref_ComZPop + state_random(0, 3));
            ref_PwrdZCnt = (short)(7 * tenth);
            ref_unPwrdZCnt = (short)(3 * tenth);
        }
        cmp_sync();
        ref_SendMessages();
        SendMessages();
        cmp_check("try", i, 0);
    }
}

/* Populations that cross each of the five lines, or not. */
static void
run_CheckGrowth(void)
{
    static const long lines5[] = { 2000, 10000, 50000, 100000, 500000 };
    int i;

    state_start();
    for (i = 0; i < 4000; i++) {
        long edge = lines5[state_random(0, 4)];

        message_state(i);
        ref_CityTime = state_random(0, 99999);
        ref_LastCityPop = state_random(0, 5) ? edge + state_random(-300, 20)
                                             : 0;
        ref_ResPop = (short)(edge / 20 + state_random(-20, 20));
        if (ref_ResPop < 0)
            ref_ResPop = 0;
        ref_ComPop = (short)state_random(0, 1) * (short)state_random(0, 30);
        ref_IndPop = (short)state_random(0, 1) * (short)state_random(0, 30);
        cmp_sync();
        ref_CheckGrowth();
        CheckGrowth();
        cmp_check("try", i, 0);
    }
}

static void
run_DoScenarioScore(void)
{
    int i;

    state_start();
    for (i = 0; i < 2000; i++) {
        int type = state_random(-1, 9);

        message_state(i);
        cmp_sync();
        ref_DoScenarioScore(type);
        DoScenarioScore(type);
        cmp_check("try, type", i, type);
    }
}

/* TickCount as the original computes it from the virtual clock, wrapping
 * (BUG-002), without calling it. */
static long
ticks(void)
{
    long t = (long)((unsigned long)ref_tk_events__vclock_usec * 1000000UL);

    return ref_tk_events__vclock_sec / 60 + t / 60;
}

/* Every message and picture, new or going on, with and without a place to
 * go to, and timed out or not. */
static void
run_doMessage(void)
{
    static const char *const last[] = {
        "", "Residents demand a Stadium.", "nothing like it"
    };
    int i;

    state_start();
    load_strings();
    for (i = 0; i < 6000; i++) {
        int k = state_random(0, 4);

        message_state(i);
        if (k == 0)
            ref_MessagePort = (short)state_random(1, 64);
        else if (k == 1)
            ref_MessagePort = (short)state_random(-60, -1);
        else if (k == 2)
            ref_MessagePort = (short)(state_random(0, 1) ? -100 : -200);
        else
            ref_MessagePort = 0;
        ref_MesNum = (short)state_random(-64, 64);
        if (state_random(0, 3) == 0)
            ref_MesNum = 0;
        ref_autoGo = (short)state_random(0, 1);
        if (state_random(0, 2) == 0)
            ref_MesX = ref_MesY = 0;
        ref_UserSoundOn = (short)(state_random(0, 3) != 0);
        ref_SoundInitialized = state_random(0, 1);
        ref_HaveLastMessage = (short)state_random(0, 1);
        strcpy(ref_LastMessage, last[state_random(0, 2)]);
        ref_tk_events__vclock_sec = 1000000000L + state_random(0, 100);
        ref_tk_events__vclock_usec = state_random(0, 999999);
        ref_LastMesTime = state_random(0, 1) ? (long)cmp_random() :
            state_random(-2000, 2000);
        if (state_random(0, 1))     /* 30 seconds ago, give or take one */
            ref_LastMesTime = ticks() - 60 * 30 + state_random(-1, 1);
        ref_rand__next = cmp_random();
        cmp_sync();
        ref_doMessage();
        doMessage();
        cmp_check("try", i, 0);
    }
    ref_tk_events__vclock_sec = 1000000000L;
    ref_tk_events__vclock_usec = 0;
}

static void
run_SetMessageField(void)
{
    static const char *const texts[] = {
        "", "Residents demand a Stadium.", "a {brace}", "x"
    };
    char a[64], b[64];
    int i;

    state_start();
    for (i = 0; i < 400; i++) {
        strcpy(a, texts[state_random(0, 3)]);
        strcpy(b, a);
        ref_HaveLastMessage = (short)state_random(0, 1);
        strcpy(ref_LastMessage, texts[state_random(0, 3)]);
        cmp_sync();
        if (i % 2) {
            short x = (short)state_random(-1, WORLD_X);
            short y = (short)state_random(-1, WORLD_Y);

            ref_DoAutoGoto(x, y, a);
            DoAutoGoto(x, y, b);
        } else {
            ref_SetMessageField(a);
            SetMessageField(b);
        }
        cmp_check("try", i, 0);
    }
}

static void
run_DoAutoGoto(void)
{
    run_SetMessageField();
}

static void
run_DoShowPicture(void)
{
    short id;

    state_start();
    for (id = -2; id <= 201; id++) {
        cmp_sync();
        ref_DoShowPicture(id);
        DoShowPicture(id);
        cmp_check("id", id, 0);
    }
}

/* Losing pauses, from each state of the pause. */
static void
game_case(int win)
{
    int i;

    state_start();
    for (i = 0; i < 40; i++) {
        message_state(i);
        cmp_sync();
        if (win) {
            ref_DoWinGame();
            DoWinGame();
        } else {
            ref_DoLoseGame();
            DoLoseGame();
        }
        cmp_check("try", i, 0);
    }
}

static void run_DoLoseGame(void) { game_case(0); }
static void run_DoWinGame(void) { game_case(1); }

const CmpCase cases_message[] = {
    { "GetIndString", run_GetIndString },
    { "SendMessages", run_SendMessages },
    { "CheckGrowth", run_CheckGrowth },
    { "DoScenarioScore", run_DoScenarioScore },
    { "doMessage", run_doMessage },
    { "DoAutoGoto", run_DoAutoGoto },
    { "SetMessageField", run_SetMessageField },
    { "DoShowPicture", run_DoShowPicture },
    { "DoLoseGame", run_DoLoseGame },
    { "DoWinGame", run_DoWinGame },
    { 0, 0 }
};
