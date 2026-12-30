/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The original's special maps, 14 of its 15 (g_smmaps.c and g_map.c): what
 * each does to a tile and which areas it colours. The city map and both views
 * show them by these rules (citymap.c, mapview.c, zoomview.c). No 3DO
 * includes: the PC tests use it too.
 *
 * Left out is the 15th, the dynamic filter, which needs a panel of sliders. */
#ifndef OVERLAY_H
#define OVERLAY_H

/* In the original's order (sim.h, ALMAP and on). */
#define OV_ALL 0
#define OV_RES 1
#define OV_COM 2
#define OV_IND 3
#define OV_POWER 4
#define OV_TRANSPORT 5
#define OV_DENSITY 6
#define OV_GROWTH 7
#define OV_TRAFFIC 8
#define OV_POLLUTION 9
#define OV_CRIME 10
#define OV_LAND 11
#define OV_FIRE 12
#define OV_POLICE 13
#define OV_COUNT 14

/* A coloured area is an even mix of the map and the colour, where the
 * original has a dot of colour on every other pixel (docs/INTERFACE.md). */
#define OV_TINTS 7                   /* 0: none */
extern const unsigned short ov_colours[OV_TINTS];
/* Two 16-bit colours at once, each channel's mean rounded down. */
#define OV_MIX(a, b) (((a) & (b)) + ((((a) ^ (b)) >> 1) & 0x3DEF3DEFUL))
#define OV_PAIR(colour) ((unsigned long)(colour) << 16 | (colour))

/* The power map has tiles of one plain colour. They are numbered on from the
 * original's 960. */
#define OV_SOLID 960
#define OV_SOLIDS 3
extern const unsigned short ov_solids[OV_SOLIDS];

/* The simulation's arrays: a byte for each 2x2 tiles, 60 by 50, or a short for
 * each 8x8, 15 by 13. Both by column. */
#define OV_W 60
#define OV_H 50
#define OV_CELL_H 13
typedef struct OvData {
    const unsigned char *density, *traffic, *pollution, *crime, *land;
    const short *growth, *fire, *police;
} OvData;

typedef struct Overlay {
    int kind;
    int filters;                     /* ov_tile changes tiles */
    int colours;                     /* tints isn't all 0 */
    unsigned char hidden[1024];      /* by tile number */
    const unsigned char *bytes;      /* one of OvData's, or NULL */
    const short *cells;
    unsigned char levels[256];       /* a byte's tint */
    unsigned char tints[OV_W][OV_H]; /* for each 2x2 tiles (ov_look) */
} Overlay;

void ov_set(Overlay *o, int kind, const OvData *data);

/* Reads the areas of the map's tiles x0 to x1 - 1, y0 to y1 - 1 into tints. */
void ov_look(Overlay *o, int x0, int y0, int x1, int y1);

/* For the views, from the tiles' palette: 16 colours, two to a word. That
 * palette and its tinted ones, one for each of ov_colours. */
void ov_palettes(const unsigned long *from, unsigned long to[][8]);
/* And tiles for ov_solids, each words long, 4 bits a pixel. Returns 0 if the
 * palette hasn't their colours. */
int ov_solid_tiles(const unsigned long *from, unsigned long *to, int words);

/* What map value v shows: a tile's number, OV_SOLID and on included, or -1 for
 * whatever it would without the overlay. Only if o->filters. */
int ov_tile(const Overlay *o, int v);

#endif
