/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 3DO sprites: the original's moving pictures (trains, helicopters and so
 * on) as cels, drawn over the map view in the same list.
 */
#ifndef SPRITEVIEW_H
#define SPRITEVIEW_H

#include "types.h"
#include "graphics.h"

/* At most this many are drawn. */
#define SV_MAX 16

typedef struct SvSprite {
    int x, y;                    /* its top left corner, in map pixels */
    int type, frame;             /* type 1 to 8, frame from 1 */
} SvSprite;

/* Loads the pictures from disc. Returns 0, or a negative error with *what
   naming the file that failed. */
Err sv_init(const char **what);

/* The cels for the first n sprites of list, seen from map pixel (sx, sy)
   at the screen's top left, linked in order. NULL if none is on the
   screen. The last has CCB_LAST set. They stay valid until the next
   call. */
CCB *sv_cels(const SvSprite *list, int n, int sx, int sy);

#endif
