/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The chalk's lines as the display gets them. With the controller each step
 * of a line goes from the middle of a tile to that of one beside it, so a
 * byte for each tile holds them all. Looking at every tile for each picture
 * is slow, so the steps that go on straight are also listed as strokes, once,
 * when the lines change. Plain C89, for live.c.
 */
#ifndef CHALK_H
#define CHALK_H

/* What goes from the middle of a tile: a step right, right and down, down,
 * left and down, or a dot, a line with no steps. */
#define CK_RIGHT 1
#define CK_RIGHT_DOWN 2
#define CK_DOWN 4
#define CK_LEFT_DOWN 8
#define CK_DOT 16

typedef struct ChalkStroke {
    unsigned char x, y, kind, steps; /* from its upper end, or its left one */
} ChalkStroke;

/* More strokes than this aren't in the views, only on the city map. */
#define CK_STROKES 2048

typedef struct Chalk {
    int nstrokes;                    /* first, so that at begins a word */
    unsigned char at[120 * 100];     /* in the map's order */
    ChalkStroke strokes[CK_STROKES];
} Chalk;

#endif
