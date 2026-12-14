/* SPDX-License-Identifier: GPL-3.0-or-later */
/* MakeSound and InitializeSound (w_sound.c), and the functions of
 * w_sprite.c that make sounds. */
#include "compare.h"
#include "state.h"

#define LOMASK 1023
#define ZONEBIT 1024

enum { TRA = 1, COP, AIR, SHI, GOD, TOR, EXP, BUS };

extern short ref_UserSoundOn, ref_NoDisasters, ref_ScenarioID;
extern int ref_SoundInitialized, ref_absDist;

extern int ref_InitializeSound(void), ref_MakeSound(char *, char *);
extern void InitializeSound(void), MakeSound(char *, char *);
extern int ref_DestroySprite(Sprite *);
extern void DestroySprite(Sprite *);

#define SPRITE(name) \
extern int ref_##name(Sprite *); extern void name(Sprite *);
SPRITE(DoCopterSprite) SPRITE(DoAirplaneSprite) SPRITE(DoShipSprite)
SPRITE(DoMonsterSprite) SPRITE(DoTornadoSprite) SPRITE(DoExplosionSprite)
SPRITE(ExplodeSprite)

static void
run_InitializeSound(void)
{
    int i;

    for (i = 0; i < 4; i++) {
        ref_UserSoundOn = (short)(i & 1);
        ref_SoundInitialized = i >> 1;
        cmp_sync();
        ref_InitializeSound();
        InitializeSound();
        cmp_check("sound", i, 0);
    }
}

static void
run_MakeSound(void)
{
    static char *const ids[] = { "Siren", "HonkHonk-Low -speed 80",
                                 "Monster -speed [MonsterSpeed]" };
    int i;

    for (i = 0; i < 12; i++) {
        ref_UserSoundOn = (short)(i & 1);
        ref_SoundInitialized = i >> 1 & 1;
        ref_rand__next = cmp_random();
        cmp_sync();
        ref_MakeSound("city", ids[i / 4]);
        MakeSound("city", ids[i / 4]);
        cmp_check("sound", i, 0);
    }
}

/* Where a burning zone would make the original read outside the map, and
 * crash (BUG-007), there are no zones. */
static void
clear_edges(void)
{
    int x, y;

    for (x = 0; x < WORLD_X; x++)
        for (y = 0; y < WORLD_Y; y++)
            if (x < 1 || x + 4 >= WORLD_X || (x == 1 && y < 1))
                ref_Map[x][y] &= ~ZONEBIT;
}

/* A sprite of its type as play has it, its values near the limits that the
 * functions test. */
static void
dress(Sprite *s)
{
    static const int frames[] = { 0, 5, 8, 11, 8, 16, 3, 7, 4 };
    static const int x_hot[] = { 0, 40, 40, 48, 48, 40, 40, 40, 40 };
    static const int y_hot[] = { 0, -8, -8, 16, 0, 16, 36, 16, -8 };

    sprite_random(s);
    s->frame = state_random(0, 5) ? state_random(1, frames[s->type]) : 0;
    s->x_hot = x_hot[s->type];
    s->y_hot = y_hot[s->type];
    s->orig_x = state_random(0, WORLD_X * 16);
    s->orig_y = state_random(0, WORLD_Y * 16);
    if (state_random(0, 1)) {
        s->dest_x = s->x + state_random(-40, 40);
        s->dest_y = s->y + state_random(-40, 40);
    }
    if (state_random(0, 1)) {
        s->orig_x = s->x + state_random(-30, 30);
        s->orig_y = s->y + state_random(-30, 30);
    }
    if (state_random(0, 1))
        s->count = state_random(0, 2);
    s->control = state_random(0, 2) ? -1 : state_random(-1, 3);
    /* A monster sent somewhere. From frame 16 the original would read past
     * the end of Gx and Gy. Only a command that nothing uses does this. */
    if (s->type == GOD && state_random(0, 2) == 0) {
        s->control = -2;
        if (s->frame == 16)
            s->frame = 15;
    }
    s->step = state_random(0, 1);
    s->flag = state_random(0, 1);
    s->dir = state_random(1, 10);
    s->new_dir = state_random(0, 2) ? s->frame : state_random(1, 8);
}

/* Put s where a tile from low to high is at its hot spot, if the map has
 * one among a few hundred places. */
static void
put_on(Sprite *s, int low, int high)
{
    int j;

    for (j = 0; j < 400; j++) {
        int x = state_random(0, WORLD_X - 1);
        int y = state_random(0, WORLD_Y - 1);
        int tile = ref_Map[x][y] & LOMASK;

        if (tile < low || tile > high)
            continue;
        s->x = x * 16 + state_random(0, 15) - s->x_hot;
        s->y = y * 16 + state_random(0, 15) - s->y_hot;
        return;
    }
}

static const short places[][2] = {
    { 2, 4 }, { 2, 20 }, { 21, 43 }, { 64, 95 }, { 208, 225 }, { 240, 826 }
};

/* New values for every sprite, and for the one that will move. */
static Sprite *
scene(int type, int i)
{
    Sprite *s = ref_made[type - 1];
    int j;

    world_random(i);
    for (j = 0; j < SPRITES; j++)
        dress(ref_made[j]);
    s->frame = s->frame ? s->frame : 1;
    if (i % 4)
        put_on(s, places[i % 6][0], places[i % 6][1]);
    if (i % 3 == 0) {
        /* On an edge of the map. */
        if (i % 2)
            s->x = state_random(0, 1) * WORLD_X * 16 - s->x_hot +
                   state_random(-9, 9);
        else
            s->y = state_random(0, 1) * WORLD_Y * 16 - s->y_hot +
                   state_random(-9, 9);
    }
    /* Some of the others within reach. */
    for (j = 0; j < SPRITES; j++)
        if (ref_made[j] != s && state_random(0, 3) == 0) {
            ref_made[j]->x = s->x + s->x_hot - ref_made[j]->x_hot +
                             state_random(-18, 18);
            ref_made[j]->y = s->y + s->y_hot - ref_made[j]->y_hot +
                             state_random(-18, 18);
        }
    if (state_random(0, 1))
        ref_Cycle = (short)(60 * state_random(0, 500));
    ref_absDist = state_random(0, 120);
    ref_NoDisasters = (short)(state_random(0, 3) == 0);
    ref_ScenarioID = (short)state_random(1, 3);
    ref_UserSoundOn = (short)(state_random(0, 7) != 0);
    ref_SoundInitialized = state_random(0, 3) != 0;
    ref_MessagePort = (short)(state_random(0, 3) == 0);
    ref_LastPicNum = (short)(state_random(0, 4) ? state_random(-28, -23)
                                                : -41);
    return s;
}

/* Free the explosions a round made, so that the next ones use them again. */
static void
tidy(void)
{
    while (ref_sim->sprite != ref_made[SPRITES - 1]) {
        ref_DestroySprite(ref_sim->sprite);
        DestroySprite(sim->sprite);
    }
}

/* Every explosion takes a block of memory, and the engine has a limited
 * number for each case. So each function has four cases, with a quarter of
 * the states each. */
#define RUN(name, type, tries) \
static void \
part_##name(int part) \
{ \
    int k, i; \
\
    sprites_start(); \
    for (k = part; k < STATES; k += 4) { \
        state_set(k); \
        clear_edges(); \
        for (i = 0; i < tries; i++) { \
            int which = type ? type : i % TYPES + 1; \
            Sprite *s = scene(which, i); \
\
            cmp_sync(); \
            ref_##name(s); \
            name(made[which - 1]); \
            cmp_check("state, try", k, i); \
            tidy(); \
        } \
    } \
} \
static void run_##name##_0(void) { part_##name(0); } \
static void run_##name##_1(void) { part_##name(1); } \
static void run_##name##_2(void) { part_##name(2); } \
static void run_##name##_3(void) { part_##name(3); }

RUN(DoCopterSprite, COP, 200)
RUN(DoAirplaneSprite, AIR, 60)
RUN(DoShipSprite, SHI, 120)
RUN(DoMonsterSprite, GOD, 150)
RUN(DoTornadoSprite, TOR, 60)
RUN(DoExplosionSprite, EXP, 100)

/* Every type. */
RUN(ExplodeSprite, 0, 40)

#define CASE(name) { #name, run_##name }
#define CASES(name) { #name, run_##name##_0 }, { #name, run_##name##_1 }, \
    { #name, run_##name##_2 }, { #name, run_##name##_3 }

const CmpCase cases_sound[] = {
    CASE(InitializeSound), CASE(MakeSound),
    CASES(DoCopterSprite), CASES(DoAirplaneSprite), CASES(DoShipSprite),
    CASES(DoMonsterSprite), CASES(DoTornadoSprite), CASES(DoExplosionSprite),
    CASES(ExplodeSprite),
    { 0, 0 }
};
