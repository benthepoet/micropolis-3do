/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The HUD's text, demand gauge and lines (tools/ui/mockups.py, hud), in the
 * interface's own font. What is behind them is bars.h's.
 */
#ifndef HUD_H
#define HUD_H

#include "types.h"
#include "graphics.h"

typedef struct HudShown {
    const char *name;                /* the city's */
    int year, month;                 /* month 0 to 11 */
    long funds;
    int tax;
    int demand[3];                   /* the original's steps, -15 to 15 */
    /* The bottom bar: at the left, red if alarm isn't 0, in the middle and at
     * the right. */
    const char *left, *middle, *right;
    int alarm;
} HudShown;

/* Loads the font. Returns 0, or a negative error with *what naming the file
   that failed. */
Err hud_init(const char **what);

/* Puts the cels of the bars there are (bars_top, bars_bottom) after list, as
   bars_join does, and returns the whole list. Only what changed since the last
   time is drawn again. */
CCB *hud_cels(CCB *list, const HudShown *h);

#endif
