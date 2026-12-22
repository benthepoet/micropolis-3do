/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The "sim" Tcl commands that set something (w_sim.c), and the port's
 * setters for them. The original's command gets "sim <Command> <value>"
 * and an interpreter with only a result buffer: the commands write their
 * result there, and Tcl_GetInt touches the interpreter only for a value
 * that isn't a number, which these never are. */
#include <stdio.h>
#include <string.h>
#include "compare.h"
#include "state.h"
#include "../../core/w_sim.h"

extern long ref_fireMaxValue, ref_policeMaxValue, ref_roadMaxValue;
extern int ref_UpdateDelayed;
extern int ref_tk_events__idle_count, cmp_idle_count;

/* The original's Tcl_Interp: its result, freeProc and errorLine. */
static struct {
    char *result;
    void *freeProc;
    int errorLine;
} interp;
static char result[256];

typedef int RefCmd(void *, int, char **);

/* The command with argv "sim name" and the values given. */
static int
ref_cmd(RefCmd *cmd, const char *name, int argc, const long *values)
{
    static char text[4][24];
    char *argv[5];
    int i;

    argv[0] = "sim";
    argv[1] = (char *)name;
    for (i = 2; i < argc; i++) {
        sprintf(text[i - 2], "%ld", values[i - 2]);
        argv[i] = text[i - 2];
    }
    argv[argc] = 0;
    interp.result = result;
    result[0] = '\0';
    return cmd(&interp, argc, argv);
}

/* Values on and beside every limit the commands check, and the ends of
 * an int. */
static const long edges[] = {
    -2147483647L - 1, -100000, -32769, -32768, -101, -100, -2, -1, 0, 1, 2,
    3, 19, 20, 21, 31, 32, 33, 99, 100, 101, 1000, 32767, 32768, 65535,
    65536, 99999, 100000, 2147483647L
};
#define EDGES ((int)(sizeof edges / sizeof edges[0]))

/* A state to set into: a map state, with the budget's maxima and the
 * pending update at random. */
static void
some_state(int i)
{
    state_set(i % STATES);
    ref_fireMaxValue = state_random(0, 3) ? state_random(0, 100000) : 0;
    ref_policeMaxValue = state_random(0, 100000);
    ref_roadMaxValue = state_random(0, 3) ? state_random(0, 100000) : -5;
    ref_UpdateDelayed = state_random(0, 1);
    /* An empty idle queue on both sides, so Kick never fills it. */
    ref_tk_events__idle_count = 0;
    cmp_idle_count = 0;
}

static long
value(int i)
{
    if (i < EDGES)
        return edges[i];
    return (long)(cmp_random() % 4000) - 2000;
}

#define SETTER(cmd, setter) \
extern int ref_SimCmd##cmd(void *, int, char **); \
static void \
run_##cmd(void) \
{ \
    int i; \
\
    sim_start(); \
    for (i = 0; i < EDGES + 200; i++) { \
        long v = value(i); \
        int a, b; \
\
        some_state(i); \
        cmp_sync(); \
        a = ref_cmd(ref_SimCmd##cmd, #cmd, 3, &v); \
        b = setter((int)v); \
        cmp_result("value", v, 0, a, b); \
        cmp_check("value", v, 0); \
    } \
}

SETTER(LakeLevel, SetLakeLevel)
SETTER(TreeLevel, SetTreeLevel)
SETTER(CurveLevel, SetCurveLevel)
SETTER(CreateIsland, SetCreateIsland)
SETTER(OverRide, SetOverRide)
SETTER(PendingTool, SetPendingTool)
SETTER(PendingX, SetPendingX)
SETTER(PendingY, SetPendingY)
SETTER(Skip, SetSkip)
SETTER(Delay, SetDelay)
SETTER(Funds, SetFundsTo)
SETTER(TaxRate, SetTaxRate)
SETTER(FireFund, SetFireFund)
SETTER(PoliceFund, SetPoliceFund)
SETTER(RoadFund, SetRoadFund)
SETTER(AutoBudget, SetAutoBudget)
SETTER(AutoGoto, SetAutoGoto)
SETTER(AutoBulldoze, SetAutoBulldoze)
SETTER(Disasters, SetDisasters)
SETTER(Sound, SetSound)
SETTER(Fill, FillMap)
SETTER(DoAnimation, SetDoAnimation)
SETTER(DoMessages, SetDoMessages)
SETTER(DoNotices, SetDoNotices)
SETTER(NeedRest, SetNeedRest)

/* Every index from one below the table to one past it, with values. */
extern int ref_SimCmdDynamicData(void *, int, char **);
static void
run_DynamicData(void)
{
    int i;

    sim_start();
    for (i = 0; i < 35 * 8; i++) {
        long v[2];
        int a, b;

        v[0] = i % 35 - 1;
        v[1] = value(i / 35 * 3 + i % 3);
        some_state(i);
        cmp_sync();
        a = ref_cmd(ref_SimCmdDynamicData, "DynamicData", 4, v);
        b = SetDynamicData((int)v[0], (int)v[1]);
        cmp_result("index, value", v[0], v[1], a, b);
        cmp_check("index, value", v[0], v[1]);
    }
}

extern int ref_SimCmdResetDynamic(void *, int, char **);
static void
run_ResetDynamic(void)
{
    int i;

    sim_start();
    for (i = 0; i < 20; i++) {
        long v[2];
        int a, b;

        some_state(i);
        v[0] = i % 32;
        v[1] = value(i);
        ref_cmd(ref_SimCmdDynamicData, "DynamicData", 4, v);
        SetDynamicData((int)v[0], (int)v[1]);
        cmp_sync();
        a = ref_cmd(ref_SimCmdResetDynamic, "ResetDynamic", 2, v);
        b = ResetDynamicData();
        cmp_result("try", i, 0, a, b);
        cmp_check("try", i, 0);
    }
}

/* The original gives the name strlen(argv[0]) + 1 bytes (BUG-018). Here
 * argv[0] is as long as the name, not "sim", so it gives the right number
 * and the two sides can be compared, the block's size too. No name here has
 * 15 letters: the engine takes a block of 16 bytes for a StringTable. */
extern int ref_SimCmdCityFileName(void *, int, char **);
static void
run_CityFileName(void)
{
    static char *const names[] = {
        "a.cty", "cities/tokyo.cty", "", "", "x", "sim", "my city.v2.cty"
    };
    int i;

    sim_start();
    for (i = 0; i < 28; i++) {
        char *argv[4], *name = names[i % 7];
        char command[32];
        int a, b;

        strcpy(command, name);
        argv[0] = command;
        argv[1] = "CityFileName";
        argv[2] = name;
        argv[3] = 0;
        interp.result = result;
        some_state(i);
        cmp_sync();
        a = ref_SimCmdCityFileName(&interp, 3, argv);
        b = SetCityFileName(name);
        cmp_result("name", i, 0, a, b);
        cmp_check("name", i, 0);
    }
}

#define CASE(name) { "SimCmd" #name, run_##name }

const CmpCase cases_settings[] = {
    CASE(LakeLevel), CASE(TreeLevel), CASE(CurveLevel), CASE(CreateIsland),
    CASE(OverRide), CASE(PendingTool), CASE(PendingX), CASE(PendingY),
    CASE(Skip), CASE(Delay), CASE(Funds), CASE(TaxRate), CASE(FireFund),
    CASE(PoliceFund), CASE(RoadFund), CASE(AutoBudget), CASE(AutoGoto),
    CASE(AutoBulldoze), CASE(Disasters), CASE(Sound), CASE(Fill),
    CASE(DynamicData), CASE(ResetDynamic), CASE(DoAnimation),
    CASE(DoMessages), CASE(DoNotices), CASE(NeedRest), CASE(CityFileName),
    { 0, 0 }
};
