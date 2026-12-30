/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The HUD's two see-through bars, for what is behind them. A quarter of the
 * picture shows through. Mixing with the screen is too slow on the FZ-1
 * (docs/INTERFACE.md, "Cost of the see-through HUD"), so whatever is behind a
 * bar is drawn with colours that are already mixed. A cel that a bar's edge
 * crosses is drawn in two pieces.
 */
#ifndef BARS_H
#define BARS_H

#include "types.h"
#include "graphics.h"

/* mockups.py's hud: a bar, and 2 rows of a plain line on its inner side. */
#define BARS_TOP 34                  /* rows 0 to 33, and the line */
#define BARS_BOTTOM 210              /* rows 210 to 239, under the line */
#define BARS_LINE 2

/* How far the view goes past the map's top and bottom with the bars there, so
 * that none of the map stays behind them. */
#define BARS_PAST_TOP (BARS_TOP + BARS_LINE)
#define BARS_PAST_BOTTOM (240 - BARS_BOTTOM + BARS_LINE)

#define BARS_PANEL 0x0C87            /* mockups.py's PANEL */
#define BARS_QUARTER 0x1CE71CE7UL    /* a quarter's bits, of two colours */
#define BARS_REST ((BARS_PANEL >> 10) * 6 / 8 << 10 | \
                   (BARS_PANEL >> 5 & 31) * 6 / 8 << 5 | \
                   (BARS_PANEL & 31) * 6 / 8)
/* Two colours, a word, as they look behind a bar: mockups.py's glass. */
#define BARS_DARK(two) (((u32)(two) >> 2 & BARS_QUARTER) + \
                        ((u32)BARS_REST << 16 | BARS_REST))

#ifdef MV_BARS
/* Which bars there are now. The views, sprites and cursor follow these. */
extern int bars_top, bars_bottom;

/* Of h rows from the screen's row y, how many can be drawn alike from there,
 * at least 1. *dark: 1 if they are behind a bar. The bars' lines cover
 * whatever is under them, so rows there count as either. */
int bars_cut(int y, int h, int *dark);

/* The black past the map's edge, as it looks behind the bars: cels to draw
 * before list. */
CCB *bars_back(CCB *list);
#else
/* The other discs have no bars. */
#define bars_cut(y, h, dark) (*(dark) = 0, (h))
#endif

/* list and then more, both with CCB_LAST set in their last. Either may be
 * NULL. */
CCB *bars_join(CCB *list, CCB *more);

/* c is one pixel, of the colour in the high half of colour[0] (two words),
 * stretched over w by h pixels at (x, y). bars_plain once, and then
 * bars_stretch. */
void bars_plain(CCB *c, u32 *colour);
void bars_stretch(CCB *c, int x, int y, int w, int h);

#endif
