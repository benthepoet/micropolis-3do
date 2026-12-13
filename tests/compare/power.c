/* SPDX-License-Identifier: GPL-3.0-or-later */
/* s_power.c, and the functions of s_msg.c that record a message. */
#include "compare.h"
#include "state.h"

#define STACK 3000
#define POWERPLANT 750
#define NUCLEAR 816
#define LOMASK 1023

extern int ref_PowerStackNum;
extern signed char ref_PowerStackX[STACK], ref_PowerStackY[STACK];
extern short *ref_PowerMap;
extern short ref_CChr9, ref_CoalPop, ref_NuclearPop;
extern short ref_MessagePort, ref_MesX, ref_MesY, ref_LastPicNum;

extern int ref_MoveMapSim(short), MoveMapSim(short);
extern short ref_TestForCond(short), TestForCond(short);
extern int ref_DoPowerScan(void), ref_PushPowerStack(void);
extern int ref_PullPowerStack(void);
extern void DoPowerScan(void), PushPowerStack(void), PullPowerStack(void);
extern int ref_ClearMes(void), ref_SendMes(int), SendMes(int);
extern void ClearMes(void);
extern void ref_SendMesAt(short, short, short), SendMesAt(short, short, short);

/* The last tile the map scan looked at: a power plant stops the scan from
 * spreading (TestForCond). */
static short
last_tile(void)
{
    static const short tiles[] = { 0, 208, POWERPLANT, NUCLEAR };

    return tiles[state_random(0, 3)];
}

static void
random_stack(int used)
{
    int i;

    for (i = 0; i < STACK; i++) {
        ref_PowerStackX[i] = (signed char)state_random(0, WORLD_X - 1);
        ref_PowerStackY[i] = (signed char)state_random(0, WORLD_Y - 1);
    }
    ref_PowerStackNum = used;
}

static void
random_power(void)
{
    int i;

    for (i = 0; i < 850; i++)
        ref_PowerMap[i] = (short)(cmp_random() >> 16);
}

/* On and around every edge, in every direction and some that aren't. */
static void
run_MoveMapSim(void)
{
    int dir, x, y;

    for (dir = -2; dir < 8; dir++)
        for (x = -3; x < WORLD_X + 3; x++)
            for (y = -3; y < WORLD_Y + 3; y += (y > 3 && y < 90) ? 10 : 1) {
                int a, b;

                ref_SMapX = (short)x;
                ref_SMapY = (short)y;
                cmp_sync();
                a = ref_MoveMapSim((short)dir);
                b = MoveMapSim((short)dir);
                cmp_result("direction, x", dir, x, a, b);
                cmp_check("x, y", x, y);
            }
}

static void
run_TestForCond(void)
{
    int k, i, dir;

    state_start();
    for (k = 0; k < STATES; k += 3) {
        state_set(k);
        random_power();
        for (i = 0; i < 200; i++) {
            /* Every edge, as well as anywhere. */
            ref_SMapX = (short)(i % 5 == 0 ? 0 : i % 5 == 1 ? WORLD_X - 1 :
                                state_random(0, WORLD_X - 1));
            ref_SMapY = (short)(i % 5 == 2 ? 0 : i % 5 == 3 ? WORLD_Y - 1 :
                                state_random(0, WORLD_Y - 1));
            ref_CChr9 = last_tile();
            for (dir = 0; dir < 5; dir++) {
                int a, b;

                cmp_sync();
                a = ref_TestForCond((short)dir);
                b = TestForCond((short)dir);
                cmp_result("state, direction", k, dir, a, b);
                cmp_check("state, direction", k, dir);
            }
        }
    }
}

/* As in play: the map scan has put every power plant on the stack. Then
 * from random stacks. Both with enough power, and too little. */
static void
run_DoPowerScan(void)
{
    int k, i, x, y;

    state_start();
    for (k = 0; k < STATES; k++)
        for (i = 0; i < 8; i++) {
            state_set(k);
            random_power();
            random_stack(i < 4 ? 0 : state_random(0, 40));
            ref_CoalPop = ref_NuclearPop = 0;
            for (x = 0; x < WORLD_X && i < 4; x++)
                for (y = 0; y < WORLD_Y; y++) {
                    int tile = ref_Map[x][y] & LOMASK;

                    if (tile != POWERPLANT && tile != NUCLEAR)
                        continue;
                    if (tile == NUCLEAR)
                        ref_NuclearPop++;
                    else
                        ref_CoalPop++;
                    ref_SMapX = (short)x;
                    ref_SMapY = (short)y;
                    ref_PushPowerStack();
                }
            if (i >= 4)
                ref_CoalPop = (short)state_random(0, 20);
            ref_CChr9 = (short)(i % 4 < 3 ? 0 : last_tile());
            ref_MessagePort = (short)(i % 2 ? 0 : state_random(-50, 50));
            cmp_sync();
            ref_DoPowerScan();
            DoPowerScan();
            cmp_check("state, stack", k, i);
        }
}

/* Every height, full and empty included. */
static void
run_PushPowerStack(void)
{
    int n;

    for (n = -1; n < STACK; n++) {
        random_stack(n);
        ref_SMapX = (short)state_random(0, WORLD_X - 1);
        ref_SMapY = (short)state_random(0, WORLD_Y - 1);
        cmp_sync();
        ref_PushPowerStack();
        PushPowerStack();
        cmp_check("height", n, 0);
    }
}

static void
run_PullPowerStack(void)
{
    int n;

    for (n = -1; n < STACK; n++) {
        random_stack(n);
        cmp_sync();
        ref_PullPowerStack();
        PullPowerStack();
        cmp_check("height", n, 0);
    }
}

/* A message waiting or none, and the last picture the same or not. */
static void
message_state(int i)
{
    ref_MessagePort = (short)(i & 1 ? state_random(-60, 60) : 0);
    ref_LastPicNum = (short)(i & 2 ? state_random(-60, 60) : 0);
    ref_MesX = (short)state_random(0, WORLD_X - 1);
    ref_MesY = (short)state_random(0, WORLD_Y - 1);
}

static void
run_ClearMes(void)
{
    int i;

    for (i = 0; i < 100; i++) {
        message_state(i);
        cmp_sync();
        ref_ClearMes();
        ClearMes();
        cmp_check("message", i, 0);
    }
}

static void
run_SendMes(void)
{
    int i, message;

    for (message = -110; message <= 110; message++)
        for (i = 0; i < 8; i++) {
            int a, b;

            message_state(i);
            if (i & 4)
                ref_LastPicNum = (short)message;
            cmp_sync();
            a = ref_SendMes(message);
            b = SendMes(message);
            cmp_result("message", message, i, a, b);
            cmp_check("message", message, i);
        }
}

static void
run_SendMesAt(void)
{
    int i, message;

    for (message = -110; message <= 110; message++)
        for (i = 0; i < 8; i++) {
            short x = (short)state_random(0, WORLD_X - 1);
            short y = (short)state_random(0, WORLD_Y - 1);

            message_state(i);
            if (i & 4)
                ref_LastPicNum = (short)message;
            cmp_sync();
            ref_SendMesAt((short)message, x, y);
            SendMesAt((short)message, x, y);
            cmp_check("message", message, i);
        }
}

const CmpCase cases_power[] = {
    { "MoveMapSim", run_MoveMapSim },
    { "TestForCond", run_TestForCond },
    { "DoPowerScan", run_DoPowerScan },
    { "PushPowerStack", run_PushPowerStack },
    { "PullPowerStack", run_PullPowerStack },
    { "ClearMes", run_ClearMes },
    { "SendMes", run_SendMes },
    { "SendMesAt", run_SendMesAt },
    { 0, 0 }
};
