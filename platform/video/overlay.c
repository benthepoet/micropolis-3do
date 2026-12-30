/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README.
 *
 * The rules of the original's small maps (overlay.h). */
#include "overlay.h"

#include <stddef.h>

#define LOMASK 1023
#define TILE_COUNT 960
#define PWRBIT 0x8000
#define CONDBIT 0x4000
#define ZONEBIT 0x0400

/* w_x.c's colours, in the 3DO's 15 bits. */
#define LIGHTGRAY 0x5EF7             /* bfbfbf */
#define YELLOW 0x7FE0                /* ffff00 */
#define ORANGE 0x7DE0                /* ff7f00 */
#define RED 0x7C00                   /* ff0000 */
#define DARKGREEN 0x01E0             /* 007f00 */
#define LIGHTGREEN 0x0380            /* 00e600 */
#define LIGHTBLUE 0x319C             /* 6666e6 */

/* g_map.c's valMap has 8 values. Two colours are in it twice. */
#define T_NONE 0
#define T_LOW 1
#define T_MEDIUM 2
#define T_HIGH 3
#define T_VERYHIGH 4
#define T_PLUS 5
#define T_VERYPLUS 6
#define T_MINUS T_HIGH
#define T_VERYMINUS T_MEDIUM

const unsigned short ov_colours[OV_TINTS] = {
    0, LIGHTGRAY, YELLOW, ORANGE, RED, DARKGREEN, LIGHTGREEN
};

/* g_smmaps.c: CONDUCTIVE, UNPOWERED and POWERED. */
#define CONDUCTIVE OV_SOLID
#define UNPOWERED (OV_SOLID + 1)
#define POWERED (OV_SOLID + 2)
const unsigned short ov_solids[OV_SOLIDS] = { LIGHTGRAY, LIGHTBLUE, RED };

/* from g_map.c: GetCI */
static int
level(int x)
{
    if (x < 50)
        return T_NONE;
    if (x < 100)
        return T_LOW;
    if (x < 150)
        return T_MEDIUM;
    if (x < 200)
        return T_HIGH;
    return T_VERYHIGH;
}

/* from g_map.c: drawRateOfGrowth */
static int
growth(int z)
{
    if (z > 100)
        return T_VERYPLUS;
    if (z > 20)
        return T_PLUS;
    if (z < -100)
        return T_VERYMINUS;
    if (z < -20)
        return T_MINUS;
    return T_NONE;
}

/* from g_smmaps.c: drawRes, drawCom, drawInd and drawLilTransMap. The traffic
 * map is drawn over the last (g_map.c, drawTrafMap). */
static int
hides(int kind, int tile)
{
    switch (kind) {
    case OV_RES:
        return tile > 422;
    case OV_COM:
        return tile > 609 || (tile >= 232 && tile < 423);
    case OV_IND:
        return (tile >= 240 && tile <= 611) || (tile >= 693 && tile <= 851) ||
               (tile >= 860 && tile <= 883) || tile >= 932;
    case OV_TRANSPORT:
    case OV_TRAFFIC:
        return tile >= 240 || (tile >= 207 && tile <= 220) || tile == 223;
    }
    return 0;
}

void
ov_set(Overlay *o, int kind, const OvData *data)
{
    int i, j;

    o->kind = kind;
    for (i = 0; i <= LOMASK; i++)
        o->hidden[i] = (unsigned char)hides(
            kind, i >= TILE_COUNT ? i - TILE_COUNT : i);
    o->filters = (kind >= OV_RES && kind <= OV_TRANSPORT) || kind == OV_TRAFFIC;
    o->bytes = NULL;
    o->cells = NULL;
    switch (kind) {
    case OV_DENSITY: o->bytes = data->density; break;
    case OV_TRAFFIC: o->bytes = data->traffic; break;
    case OV_POLLUTION: o->bytes = data->pollution; break;
    case OV_CRIME: o->bytes = data->crime; break;
    case OV_LAND: o->bytes = data->land; break;
    case OV_GROWTH: o->cells = data->growth; break;
    case OV_FIRE: o->cells = data->fire; break;
    case OV_POLICE: o->cells = data->police; break;
    }
    o->colours = o->bytes != NULL || o->cells != NULL;
    /* drawPolMap adds 10. */
    for (i = 0; i < 256; i++)
        o->levels[i] = (unsigned char)level(
            kind == OV_POLLUTION ? 10 + i : i);
    for (i = 0; i < OV_W; i++)
        for (j = 0; j < OV_H; j++)
            o->tints[i][j] = T_NONE;
}

void
ov_look(Overlay *o, int x0, int y0, int x1, int y1)
{
    int x, y;

    if (!o->colours)
        return;
    x0 = x0 < 0 ? 0 : x0 / 2;
    y0 = y0 < 0 ? 0 : y0 / 2;
    x1 = x1 > 2 * OV_W ? OV_W : (x1 + 1) / 2;
    y1 = y1 > 2 * OV_H ? OV_H : (y1 + 1) / 2;
    for (x = x0; x < x1; x++) {
        unsigned char *to = o->tints[x];

        if (o->bytes != NULL) {
            const unsigned char *from = o->bytes + x * OV_H;

            for (y = y0; y < y1; y++)
                to[y] = o->levels[from[y]];
        } else {
            const short *from = o->cells + x / 4 * OV_CELL_H;

            for (y = y0; y < y1; y++) {
                int v = from[y / 4];

                to[y] = (unsigned char)(o->kind == OV_GROWTH ? growth(v) :
                                        level(v));
            }
        }
    }
}

int
ov_tile(const Overlay *o, int v)
{
    if (o->kind == OV_POWER) {
        /* from g_smmaps.c: drawPower */
        int tile = v & LOMASK;

        if (tile >= TILE_COUNT)
            tile -= TILE_COUNT;
        if (tile <= 63)
            return -1;
        if (v & ZONEBIT)
            return (v & PWRBIT) ? POWERED : UNPOWERED;
        return (v & CONDBIT) ? CONDUCTIVE : 0;
    }
    return o->hidden[v & LOMASK] ? 0 : -1;
}

void
ov_palettes(const unsigned long *from, unsigned long to[][8])
{
    int i, j;

    for (i = 0; i < OV_TINTS; i++)
        for (j = 0; j < 8; j++)
            to[i][j] = i == 0 ? from[j] :
                       OV_MIX(from[j], OV_PAIR(ov_colours[i]));
}

int
ov_solid_tiles(const unsigned long *from, unsigned long *to, int words)
{
    int i, j, k;

    for (i = 0; i < OV_SOLIDS; i++) {
        for (j = 0; j < 16; j++)
            if ((from[j / 2] >> (j % 2 ? 0 : 16) & 0xFFFF) == ov_solids[i])
                break;
        if (j == 16)
            return 0;
        for (k = 0; k < words; k++)
            *to++ = (unsigned long)j * 0x11111111UL;
    }
    return 1;
}
