/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include <stdlib.h>
#include "compare.h"
#include "state.h"

extern int ref_initMapArrays(void);
extern void initMapArrays(void);

/* A city file is 3,120 bytes of history and then the map, column by
 * column, in big-endian 16-bit words. */
#define MAP_OFFSET 3120L

const char *const state_cities[] = {
    "about.cty",
    "badnews.cty",
    "bluebird.cty",
    "bruce.cty",
    "deadwood.cty",
    "finnigan.cty",
    "freds.cty",
    "haight.cty",
    "happisle.cty",
    "joffburg.cty",
    "kamakura.cty",
    "kobe.cty",
    "kowloon.cty",
    "kyoto.cty",
    "linecity.cty",
    "med_isle.cty",
    "ndulls.cty",
    "neatmap.cty",
    "radial.cty",
    "senri.cty",
    "southpac.cty",
    "splats.cty",
    "wetcity.cty",
    "yokohama.cty"
};
typedef char check_cities[sizeof state_cities / sizeof state_cities[0] == CITIES ? 1 : -1];

int
state_random(int low, int high)
{
    return low + (int)(cmp_random() % (unsigned long)(high - low + 1));
}

void
state_start(void)
{
    /* The port still has the last case's values until it is synced. */
    cmp_sync();
    ref_initMapArrays();
    initMapArrays();
}

static void
load_city(const char *name)
{
    char path[512];
    FILE *f;
    int x, y;

    sprintf(path, "%s/%s", CITY_DIR, name);
    f = fopen(path, "rb");
    if (!f || fseek(f, MAP_OFFSET, SEEK_SET) != 0) {
        printf("state: can't read %s\n", path);
        exit(1);
    }
    for (x = 0; x < WORLD_X; x++)
        for (y = 0; y < WORLD_Y; y++) {
            int high = getc(f);
            int low = getc(f);

            if (low == EOF) {
                printf("state: %s is too short\n", path);
                exit(1);
            }
            ref_Map[x][y] = (short)(high << 8 | low);
        }
    fclose(f);
}

/* Bytes: all values, small ones, or mostly zero. */
static void
fill_bytes(unsigned char **rows, int w, int h, int how)
{
    int x, y;

    for (x = 0; x < w; x++)
        for (y = 0; y < h; y++)
            rows[x][y] = (unsigned char)(how == 0 ? state_random(0, 255) :
                how == 1 ? state_random(0, 20) :
                state_random(0, 9) ? 0 : state_random(0, 255));
}

/* The bytes before and after an overlay's block, as far as one column of
 * it. The engine leaves a gap of zeros after each block (at least 64 bytes),
 * and a pass that read one column outside the block would find there the 0
 * that the original adds for a neighbour off the edge. With 255 it shows.
 * The same bytes every state, so that cmp_random's sequence is unchanged. */
static void
fill_around(unsigned char **rows, int w, int h)
{
    int y;

    for (y = 0; y < h; y++) {
        rows[0][y - h] = 255;
        rows[w - 1][h + y] = 255;
    }
}

/* Shorts: station cover as play gives, all values, or near zero. */
static void
fill_shorts(short map[SmX][SmY], int how)
{
    int x, y;

    for (x = 0; x < SmX; x++)
        for (y = 0; y < SmY; y++)
            map[x][y] = (short)(how == 0 ? state_random(0, 1000) :
                how == 1 ? state_random(-32768, 32767) :
                state_random(-3, 3));
}

void
state_set(int k)
{
    int x, y, how = k % 3;

    if (k < CITIES)
        load_city(state_cities[k]);
    else
        for (x = 0; x < WORLD_X; x++)
            for (y = 0; y < WORLD_Y; y++)
                ref_Map[x][y] = (short)(cmp_random() >> 16);
    fill_bytes(ref_PopDensity, HWLDX, HWLDY, how);
    fill_bytes(ref_TrfDensity, HWLDX, HWLDY, how);
    fill_bytes(ref_PollutionMem, HWLDX, HWLDY, how);
    fill_bytes(ref_LandValueMem, HWLDX, HWLDY, how);
    fill_bytes(ref_CrimeMem, HWLDX, HWLDY, how);
    fill_bytes(ref_tem, HWLDX, HWLDY, how);
    fill_bytes(ref_tem2, HWLDX, HWLDY, how);
    fill_bytes(ref_TerrainMem, QWX, QWY, how);
    fill_bytes(ref_Qtem, QWX, QWY, how);
    fill_around(ref_PopDensity, HWLDX, HWLDY);
    fill_around(ref_TrfDensity, HWLDX, HWLDY);
    fill_around(ref_PollutionMem, HWLDX, HWLDY);
    fill_around(ref_LandValueMem, HWLDX, HWLDY);
    fill_around(ref_CrimeMem, HWLDX, HWLDY);
    fill_around(ref_tem, HWLDX, HWLDY);
    fill_around(ref_tem2, HWLDX, HWLDY);
    fill_around(ref_TerrainMem, QWX, QWY);
    fill_around(ref_Qtem, QWX, QWY);
    fill_shorts(ref_RateOGMem, how);
    fill_shorts(ref_FireStMap, how);
    fill_shorts(ref_PoliceMap, how);
    fill_shorts(ref_PoliceMapEffect, how);
    fill_shorts(ref_FireRate, how);
    fill_shorts(ref_ComRate, how);
    fill_shorts(ref_STem, how);
    ref_SMapX = (short)state_random(0, WORLD_X - 1);
    ref_SMapY = (short)state_random(0, WORLD_Y - 1);
    ref_rand__next = cmp_random();
}

extern Sim *ref_MakeNewSim(void), *MakeNewSim(void);
extern Sprite *ref_NewSprite(char *, int, int, int);
extern Sprite *NewSprite(char *, int, int, int);

Sprite *ref_made[SPRITES], *made[SPRITES];

/* The map and an empty sprite list. Once a case. */
void
sim_start(void)
{
    state_start();
    ref_sim = ref_MakeNewSim();
    sim = MakeNewSim();
}

/* And some sprites, of every type at least once. A named one isn't
 * destroyed when its frame is 0. */
void
sprites_start(void)
{
    int i;

    sim_start();
    for (i = 0; i < SPRITES; i++) {
        char *name = i % 3 ? "" : "named";

        ref_made[i] = ref_NewSprite(name, i % TYPES + 1, 0, 0);
        made[i] = NewSprite(name, i % TYPES + 1, 0, 0);
    }
}

/* New values for a sprite, on the map or a little off it. */
void
sprite_random(Sprite *s)
{
    s->frame = state_random(0, 3) ? state_random(1, 8) : 0;
    s->x = state_random(-100, WORLD_X * 16 + 50);
    s->y = state_random(-100, WORLD_Y * 16 + 50);
    s->x_hot = state_random(0, 48);
    s->y_hot = state_random(-8, 40);
    s->dest_x = state_random(0, WORLD_X * 16);
    s->dest_y = state_random(0, WORLD_Y * 16);
    s->count = state_random(0, 300);
    s->sound_count = state_random(0, 3);
    s->dir = state_random(0, 4);
    s->control = state_random(-2, 3);
}

/* What a generator or a message can depend on. Each type's sprite is
 * missing, or there but with no frame, or there. */
void
world_random(int i)
{
    int type;

    for (type = 1; type <= TYPES; type++) {
        ref_GlobalSprites[type] = ref_made[type - 1];
        sprite_random(ref_made[type - 1]);
        if (state_random(0, 2) == 0)
            ref_made[type - 1]->frame = 0;
    }
    /* Few, because making one takes memory. */
    if (i % 4 == 0)
        ref_GlobalSprites[i / 4 % TYPES + 1] = 0;
    ref_TotalPop = (short)state_random(0, 60);
    ref_PolMaxX = (short)state_random(0, WORLD_X - 1);
    ref_PolMaxY = (short)state_random(0, WORLD_Y - 1);
    ref_MessagePort = (short)state_random(-1, 1);
    ref_LastPicNum = (short)state_random(-23, -20);
    ref_Cycle = (short)state_random(0, 32767);
    ref_DoAnimation = state_random(0, 1);
    ref_rand__next = cmp_random();
}
