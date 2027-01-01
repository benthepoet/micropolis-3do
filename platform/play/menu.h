/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The menu (docs/INTERFACE.md, 07 to 09 and 19): what is in it, and what the
 * buttons do there. The display's task runs all of it. What is for the city
 * goes through ask, as the tools do. The city holds while it is open.
 */
#ifndef MENU_H
#define MENU_H

#include "types.h"
#include "graphics.h"
#include "live.h"

/* Blanks between two pictures: while the view moves, and while it doesn't. The
 * owner chooses (docs/TIMESLICE.md, "How often to draw"). */
typedef struct MenuRate {
    int moving, still;
} MenuRate;
extern const MenuRate mn_rates[];

/* What the testing lines set. */
extern int mn_rate, mn_figures, mn_follow;
/* And what they show: the longest drawing of each, in us. */
typedef struct MenuTimes {
    unsigned long menu, start, brief;
    unsigned long map_made, map_whole, map_moved;
} MenuTimes;
extern MenuTimes mn_times;

/* Opens it, at the line where it was left. */
void mn_open(const LiveShown *now);
/* For a test's picture. what: a line of the menu, 10 and the line for what is
 * beside that line too, or 20 and a disaster for its question. */
void mn_show(int what, const LiveShown *now);

/* The buttons that went down. ask: as cursor.h's. */
#define MN_STAY 0
#define MN_LEFT 1                    /* back to the map */
#define MN_MAP 2                     /* to the city map */
#define MN_START 3                   /* to the Start screen */
#define MN_FOLLOW 4                  /* back, and the view follows mn_follow */
int mn_buttons(u32 pressed, const LiveShown *now, int (*ask)(int, int));

/* What the next screen, of the two in turn, lacks. */
#define MN_SAME 0
#define MN_LINES 1                   /* mn_draw alone is enough */
#define MN_ALL 2                     /* the map first, without the HUD */
int mn_due(const LiveShown *now);
/* Draws it. Once for each time mn_due wants it, with what that said. */
void mn_draw(Item bitmap, const LiveShown *now, int due);

#endif
