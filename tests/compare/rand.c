/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Cases for the random-number functions: rand.c, and Rand to SeedRand in
 * s_sim.c. */
#include "compare.h"

extern unsigned long ref_rand__next;
extern int ref_sim_rand(void), sim_rand(void);
extern void ref_sim_srand(unsigned int), sim_srand(unsigned int);
extern int ref_Rand16(void), Rand16(void);
extern int ref_Rand16Signed(void), Rand16Signed(void);
extern short ref_Rand(short), Rand(short);
extern int ref_SeedRand(int);
extern void SeedRand(int);

static const unsigned long edges[] = {
    0UL, 1UL, 2UL, 0x7fffffffUL, 0x80000000UL, 0x80000001UL, 0xffffffffUL
};
#define EDGES (sizeof edges / sizeof edges[0])
#define STARTS 200
#define LENGTH 10000

static unsigned long
start(int i)
{
    return i < (int)EDGES ? edges[i] : cmp_random();
}

/* Long sequences from many states: results and the final state. */
static void
sequences(int (*ref)(void), int (*port)(void))
{
    int i, k;

    for (i = 0; i < STARTS; i++) {
        unsigned long from = start(i);

        ref_rand__next = from;
        cmp_sync();
        for (k = 0; k < LENGTH; k++) {
            int a = ref();
            int b = port();

            cmp_result("state, call", (long)from, k, a, b);
        }
        cmp_check("state", (long)from, 0);
    }
}

static void run_sim_rand(void) { sequences(ref_sim_rand, sim_rand); }
static void run_Rand16(void) { sequences(ref_Rand16, Rand16); }
static void run_Rand16Signed(void)
{
    sequences(ref_Rand16Signed, Rand16Signed);
}

/* PORT_PLAN M0b: the same sequence from a known seed. */
static void
run_sim_srand(void)
{
    int i, k;

    for (i = 0; i < STARTS; i++) {
        unsigned long seed = start(i);

        ref_rand__next = cmp_random();
        cmp_sync();
        ref_sim_srand((unsigned int)seed);
        sim_srand((unsigned int)seed);
        cmp_check("seed", (long)seed, 0);
        cmp_sync();
        for (k = 0; k < LENGTH; k++) {
            int a = ref_sim_rand();
            int b = sim_rand();

            cmp_result("seed, call", (long)seed, k, a, b);
        }
        cmp_check("after seed", (long)seed, 0);
    }
}

static void
run_SeedRand(void)
{
    int i;

    for (i = 0; i < STARTS; i++) {
        unsigned long seed = start(i);

        ref_rand__next = cmp_random();
        cmp_sync();
        ref_SeedRand((int)seed);
        SeedRand((int)seed);
        cmp_check("seed", (long)seed, 0);
    }
}

/* Every range a short can hold, except -1: the original divides by
 * range + 1. */
static void
run_Rand(void)
{
    long range;
    int k;

    for (range = -32768L; range <= 32767L; range++) {
        if (range == -1)
            continue;
        ref_rand__next = cmp_random();
        if ((range & 255) == 0)
            cmp_sync();
        else
            sim_srand((unsigned int)ref_rand__next);
        for (k = 0; k < 40; k++) {
            short a = ref_Rand((short)range);
            short b = Rand((short)range);

            cmp_result("range, call", range, k, a, b);
        }
        if ((range & 255) == 0)
            cmp_check("range", range, 0);
    }
}

const CmpCase cases_rand[] = {
    { "sim_rand", run_sim_rand },
    { "sim_srand", run_sim_srand },
    { "Rand16", run_Rand16 },
    { "Rand16Signed", run_Rand16Signed },
    { "Rand", run_Rand },
    { "SeedRand", run_SeedRand },
    { 0, 0 }
};
