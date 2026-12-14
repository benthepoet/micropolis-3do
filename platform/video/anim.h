/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What the display shows for a map tile, where that isn't the tile itself:
 * animation on the display's own clock, and the factories' smoke (anim.c).
 * No 3DO includes: the PC draws the same for the checks. */
#ifndef ANIM_H
#define ANIM_H

#define ANIM_FRAMES 8
/* The frame the preview's check holds (platform/preview/check.sh). */
#define CHECK_FRAME 3

typedef struct Anim {
    /* What tile t shows at frame f of the display's clock: frames[f][t]. */
    unsigned short frames[ANIM_FRAMES][1024];
    /* Not 0 for a tile that may be one of a factory's chimneys. */
    unsigned char chimney[1024];
    /* What the chimney tile at (x, y) shows. */
    int (*smoke)(const struct Anim *, const unsigned short *map, int x, int y,
                 int frame);
} Anim;

extern Anim anim;

void anim_init(void);

/* Fires near each other start on different frames, so that they don't
 * flicker together. The simulation starts them at random ones. */
#define ANIM_IS_FIRE(v) (((v) & 1016) == 56)
/* The lowest chimney tile (anim.c): most tiles in view are below it. */
#define ANIM_LOW_CHIMNEY 641
/* What map value v at (x, y) shows. now is a->frames[f], looked up once for
 * a whole picture. */
#define ANIM_SHOWN(a, now, map, v, x, y, f) \
    (((v) & 1023) >= ANIM_LOW_CHIMNEY && (a)->chimney[(v) & 1023] ? \
         (a)->smoke((a), (map), (x), (y), (f)) : \
     !((v) & 0x800) ? (v) : \
     ANIM_IS_FIRE(v) ? (a)->frames[((f) + (x) * 5 + (y) * 3) & \
                                   (ANIM_FRAMES - 1)][(v) & 1023] : \
     (now)[(v) & 1023])

#endif
