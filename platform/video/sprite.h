/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A sprite to draw (spriteview.h). No 3DO includes: the code that copies
 * them from the core builds on the PC too. */
#ifndef SPRITE_H
#define SPRITE_H

/* At most this many are drawn. */
#define SV_MAX 16

typedef struct SvSprite {
    int x, y;                    /* its top left corner, in map pixels */
    int type, frame;             /* type 1 to 8, frame from 1 */
} SvSprite;

#endif
