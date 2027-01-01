/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 3DO menu, over the map (docs/INTERFACE.md, screens 07 to 09 and 19).
 */
#ifndef MENUVIEW_H
#define MENUVIEW_H

#include "types.h"
#include "graphics.h"

#define MU_LINES 10                  /* the most there can be */

typedef struct MuLine {
    const char *text, *value;        /* the value at the right, or "" */
    int on;                          /* its value is bright */
    int dim;                         /* it can't be chosen: the menu's own */
} MuLine;

/* After text_init. */
void mu_init(void);

/* The menu, with the line at pick chosen, and beside it that line's own n
 * lines, if there are any, with the one at line chosen. whole: with everything
 * around it, over the map just drawn. Otherwise the last thing on this screen
 * must be the menu with nothing beside it, or with the same n at the same
 * pick. */
void mu_lines(Item bitmap, int whole, const MuLine *all, int nall, int pick,
              const MuLine *own, int n, int line);
/* The question before a disaster. action is how it ends. */
void mu_question(Item bitmap, int whole, const char *action, int yes);

#endif
