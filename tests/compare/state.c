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

static const char *const cities[] = {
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
typedef char check_cities[sizeof cities / sizeof cities[0] == CITIES ? 1 : -1];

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
        load_city(cities[k]);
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
