/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Lines of text in the interface's own font (tools/ui/font.py). Each is a
 * small cel, 1 bit a pixel, with the background see-through. It is only written
 * again when it changes (docs/DRAWING.md, section 2).
 */
#ifndef TEXT_H
#define TEXT_H

#include "types.h"
#include "graphics.h"

/* mockups.py's colours, and the safe area's sides. */
#define TX_WHITE 0x7BDE
#define TX_GREY 0x52B7
#define TX_YELLOW 0x7F6A
#define TX_RED 0x7D8B
#define TX_GREEN 0x338E
#define TX_DIM 0x35D1
#define TX_BLACK 0x0421
#define TX_X0 16
#define TX_X1 296

#define TX_ROWS 9
#define TX_WORDS 9                   /* a row: 288 pixels */
#define TX_LONGEST 48                /* characters, with the end */

/* x is where it starts, where its middle is, or where it ends. */
#define TX_LEFT 0
#define TX_MIDDLE 1
#define TX_RIGHT 2

typedef struct Text {
    CCB cel;                         /* ccb_Width 0: there is nothing to draw */
    u32 colours[1];
    u32 bits[TX_ROWS * TX_WORDS];
    char shown[TX_LONGEST];
    int x, side;
} Text;

/* Loads the font. Returns 0, or a negative error with *what naming the file
   that failed. */
Err text_init(const char **what);

/* Once for each Text, before the rest. */
void text_place(Text *t, int x, int y, int side, int colour);
void text_colour(Text *t, int colour);
/* t says s from now on. What doesn't fit in a row is left out. */
void text_write(Text *t, const char *s);
/* Its width in pixels. */
#define text_width(t) ((int)(t)->cel.ccb_Width)

/* A character: its width, and then its rows from the top bit on. */
const u32 *text_glyph(int ch);

#endif
