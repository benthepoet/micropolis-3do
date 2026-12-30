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

/* Steps that go on straight, in one word, so that one store changes it: the
 * tile at its upper end, or its left one, the kind, and how many steps. */
#define CK_STROKE(x, y, kind, steps) \
    ((unsigned long)(x) << 24 | (unsigned long)(y) << 16 | \
     (unsigned long)(kind) << 8 | (unsigned long)(steps))
#define CK_X(s) ((int)((s) >> 24))
#define CK_Y(s) ((int)((s) >> 16 & 255))
#define CK_KIND(s) ((int)((s) >> 8 & 255))
#define CK_STEPS(s) ((int)((s) & 255))

/* More strokes than this aren't in the views, only on the city map. */
#ifndef CK_STROKES                   /* a test has fewer */
#define CK_STROKES 2048
#endif

/* The display can interrupt the city anywhere, so a stroke is written before
 * it is counted. */
typedef struct Chalk {
    volatile int nstrokes;           /* first, so that at begins a word */
    unsigned char at[120 * 100];     /* in the map's order */
    volatile unsigned long strokes[CK_STROKES];
} Chalk;

void chalk_clear(Chalk *c);

/* What goes from one tile to one beside it: the kind, and in *x and *y the
 * tile that has it. */
int chalk_step(int x0, int y0, int x1, int y1, int *x, int *y);

/* Lists the strokes of what at has. */
void chalk_list(Chalk *c);

/* Adds a step or a dot, to the last stroke if that goes on. 0: the list is
 * full, and only at has it. over isn't 0: the last stroke is a dot that this
 * step takes the place of. */
int chalk_add(Chalk *c, int x, int y, int kind, int over);

#endif
