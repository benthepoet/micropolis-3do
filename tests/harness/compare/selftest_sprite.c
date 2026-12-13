/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The self-test's sprite cases: addresses inside allocated memory. They
 * run against the original's own code compiled twice (selftest.sh), not
 * against core/. */
#include "compare.h"

#define TYPES 8                 /* 1 to 8 */

typedef struct Sprite { struct Sprite *next; } Sprite;
typedef struct Sim Sim;

extern Sim *ref_sim, *sim;
extern Sprite *ref_GlobalSprites[TYPES + 1], *GlobalSprites[TYPES + 1];
extern Sim *ref_MakeNewSim(void), *MakeNewSim(void);
extern Sprite *ref_NewSprite(char *, int, int, int);
extern Sprite *NewSprite(char *, int, int, int);
extern Sprite *ref_GetSprite(int), *GetSprite(int);
extern int ref_InitSprite(Sprite *, int, int), InitSprite(Sprite *, int, int);
extern int ref_DestroySprite(Sprite *), DestroySprite(Sprite *);

static Sprite *ref_made[2 * TYPES], *made[2 * TYPES];

static void
start(void)
{
    ref_sim = ref_MakeNewSim();
    sim = MakeNewSim();
}

/* Two of each type. */
static void
make(int i, int sync)
{
    if (sync)
        cmp_sync();
    ref_made[i] = ref_NewSprite("made up", i / 2 + 1, 70 * i, 90 * i);
    made[i] = NewSprite("made up", i / 2 + 1, 70 * i, 90 * i);
    cmp_pointer("sprite", i, 0, ref_made[i], made[i]);
    if (sync)
        cmp_check("sprite", i, 0);
}

static void
run_MakeNewSim(void)
{
    cmp_sync();
    start();
    cmp_check("sim", 0, 0);
}

static void
run_NewSprite(void)
{
    int i;

    start();
    for (i = 0; i < 2 * TYPES; i++)
        make(i, 1);
}

/* The list is there before the first sync. */
static void
run_GetSprite(void)
{
    int i;

    start();
    for (i = 0; i < 2 * TYPES; i++)
        make(i, 0);
    cmp_sync();
    for (i = 0; i <= TYPES; i++)
        cmp_pointer("type", i, 0, ref_GetSprite(i), GetSprite(i));
    cmp_check("types", TYPES, 0);
}

static void
run_InitSprite(void)
{
    int i;

    start();
    for (i = 0; i < 2 * TYPES; i++)
        make(i, 0);
    for (i = 0; i < 2 * TYPES; i++) {
        cmp_sync();
        ref_InitSprite(ref_made[i], 1900 - 90 * i, 80 * i);
        InitSprite(made[i], 1900 - 90 * i, 80 * i);
        cmp_check("sprite", i, 0);
    }
}

/* From the middle of the list and the ends, then made again. */
static void
run_DestroySprite(void)
{
    int i;

    start();
    for (i = 0; i < 2 * TYPES; i++)
        make(i, 0);
    for (i = 0; i < 2 * TYPES; i++) {
        int n = (5 * i + 7) % (2 * TYPES);

        cmp_sync();
        ref_DestroySprite(ref_made[n]);
        DestroySprite(made[n]);
        cmp_check("sprite", n, 0);
    }
    for (i = 0; i < 2 * TYPES; i++)
        make(i, 1);
}

const CmpCase cases_selftest_sprite[] = {
    { "MakeNewSim", run_MakeNewSim },
    { "NewSprite", run_NewSprite },
    { "GetSprite", run_GetSprite },
    { "InitSprite", run_InitSprite },
    { "DestroySprite", run_DestroySprite },
    { 0, 0 }
};
