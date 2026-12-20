/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README.
 *
 * Looks for buildings drawn wrong. Runs each city given and, every 16 steps,
 * compares every building's tiles with its layout. The power plants are off
 * for the second and fourth fifths of the run, and fires are started in the
 * last. It does this for the map, as the original draws it, and for what our
 * display shows (platform/video/anim.c). Exits with 1 if our display shows
 * anything wrong.
 *   layout STEPS STRINGS CITY...
 * STRINGS is res/stri.301, the messages.
 *
 * A building's tiles are numbered row by row. These also count as right:
 * - fire, flood, radiation and rubble (below ROADBASE), and explosions;
 * - a tile's own animation: what aniTile leads to from it;
 * - the tiles of a stadium's game, and a coal plant's smoke;
 * - the moving pumps of one factory (SetSmoke), in their place;
 * - what was already odd in the city file: in a few, something was built over
 *   the edge of an empty lot, or two buildings overlap. */
#include <stdio.h>
#include <stdlib.h>
#include "../../core/sim.h"
#include "../video/anim.h"
#include "city.h"

extern short aniTile[];

int SeedValue(void) { return 1; }
void *MemAllocZero(int size) { return calloc(1, (size_t)size); }
void *MemAlloc(int size) { return malloc((size_t)size); }
void MemFree(void *p) { free(p); }

#define PLANTS 200
static struct { short x, y; } plants[PLANTS];
static int nplants;

/* [building's centre][place in it][0: the map, 1: the display] */
static struct { long count; short tile; } wrong[1024][36][2];
static long checked;
static char odd[WORLD_X][WORLD_Y];   /* in the city file */
static char used[WORLD_X][WORLD_Y];  /* a building there covers it */

/* The building's width, or 0 if centre isn't one. *first: how far its first
 * tile is from the centre, along and down. */
static int
width(int centre, int *first)
{
    *first = 1;
    switch (centre) {
    case PORT: case POWERPLANT: case STADIUM: case FULLSTADIUM: case NUCLEAR:
        return 4;
    case AIRPORT:
        return 6;
    case FIRESTATION: case POLICESTATION:
        return 3;
    }
    if (centre >= RESBASE && centre < PORTBASE)
        return 3;
    return 0;
}

static int
right(int centre, int place, int want, int got)
{
    int i, t = want;

    if (got < ROADBASE || (got >= TINYEXP && got <= LASTTINYEXP))
        return 1;
    /* An empty residential lot's houses, anywhere but the centre. */
    if (centre == FREEZ && place != 4 && got >= LHTHR && got <= HHTHR)
        return 1;
    for (i = 0; i < 9; i++) {
        if (got == t)
            return 1;
        t = aniTile[t];
    }
    if (centre == IZB)
        return place == 0 && got >= SMOKEBASE && got < SMOKEBASE + 8;
    if (centre == FULLSTADIUM)
        return (place == 6 && got >= FOOTBALLGAME1 && got < FOOTBALLGAME2) ||
               (place == 10 && got >= FOOTBALLGAME2 && got < FOOTBALLGAME2 + 8);
    return 0;
}

static void
look(int loading)
{
    const unsigned short *map = city_map();
    int x, y, i, w, first, side;

    for (x = 0; x < WORLD_X; x++)
        for (y = 0; y < WORLD_Y; y++) {
            int v = map[x * WORLD_Y + y], centre = v & LOMASK;

            if (!(v & ZONEBIT) || (w = width(centre, &first)) == 0)
                continue;
            checked++;
            for (i = 0; i < w * w; i++) {
                int tx = x - first + i % w, ty = y - first + i / w;
                int want = centre - first * w - first + i;

                if (tx < 0 || ty < 0 || tx >= WORLD_X || ty >= WORLD_Y)
                    continue;
                if (loading) {
                    if (used[tx][ty] ||
                        !right(centre, i, want,
                               map[tx * WORLD_Y + ty] & LOMASK))
                        odd[tx][ty] = 1;
                    used[tx][ty] = 1;
                    continue;
                }
                if (odd[tx][ty])
                    continue;
                for (side = 0; side < 2; side++) {
                    int got = map[tx * WORLD_Y + ty];

                    if (side)
                        got = ANIM_SHOWN(&anim, anim.frames[0], map, got, tx,
                                         ty, 0);
                    got &= LOMASK;
                    if (right(centre, i, want, got))
                        continue;
                    wrong[centre][i][side].count++;
                    wrong[centre][i][side].tile = (short)got;
                }
            }
        }
}

static void
power(int on)
{
    int i, x, y;

    if (!on) {
        nplants = 0;
        for (x = 0; x < WORLD_X; x++)
            for (y = 0; y < WORLD_Y; y++)
                if ((Map[x][y] & ZONEBIT) && nplants < PLANTS &&
                    ((Map[x][y] & LOMASK) == POWERPLANT ||
                     (Map[x][y] & LOMASK) == NUCLEAR)) {
                    plants[nplants].x = (short)x;
                    plants[nplants++].y = (short)y;
                }
    }
    for (i = 0; i < nplants; i++)
        if (on)
            Map[plants[i].x][plants[i].y] |= ZONEBIT;
        else
            Map[plants[i].x][plants[i].y] &= ~ZONEBIT;
}

int
main(int argc, char **argv)
{
    static unsigned char data[CITY_BYTES];
    static char strings[16384];
    long steps, i, size;
    int n, c, p, bad = 0, part, was;
    FILE *f;

    if (argc < 4)
        return 2;
    steps = atol(argv[1]);
    city_init();
    f = fopen(argv[2], "rb");
    size = f != NULL ? (long)fread(strings, 1, sizeof strings, f) : 0;
    if (f == NULL || size <= 0 || size == (long)sizeof strings) {
        fprintf(stderr, "layout: can't read %s\n", argv[2]);
        return 2;
    }
    fclose(f);
    city_strings(301, strings, size);
    anim_init();
    for (n = 3; n < argc; n++) {
        f = fopen(argv[n], "rb");
        if (f == NULL || fread(data, 1, (size_t)CITY_BYTES, f) != (size_t)CITY_BYTES) {
            fprintf(stderr, "layout: can't read %s\n", argv[n]);
            return 2;
        }
        fclose(f);
        city_load(data);
        for (i = 0; i < WORLD_X * (long)WORLD_Y; i++)
            odd[i / WORLD_Y][i % WORLD_Y] =
                used[i / WORLD_Y][i % WORLD_Y] = 0;
        look(1);
        was = 0;
        for (i = 0; i < steps; i++) {
            part = (int)(i * 5 / steps);
            if (part != was) {
                power(part % 2 == 0);
                was = part;
            }
            if (part == 4 && i % 64 == 0)
                Map[Rand(WORLD_X - 1)][Rand(WORLD_Y - 1)] = FIRE + ANIMBIT;
            city_step();
            if (i % 16 == 15)
                look(0);
        }
    }
    printf("layout: %d cities, %ld buildings looked at\n", argc - 3, checked);
    for (c = 0; c < 1024; c++)
        for (p = 0; p < 36; p++)
            if (wrong[c][p][0].count || wrong[c][p][1].count) {
                printf("  building %d, tile %d: wrong on the map %ld times "
                       "(last %d), on our display %ld (last %d)\n", c, p,
                       wrong[c][p][0].count, wrong[c][p][0].tile,
                       wrong[c][p][1].count, wrong[c][p][1].tile);
                if (wrong[c][p][1].count)
                    bad = 1;
            }
    return bad;
}
