/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The tools' screen (tools/ui/mockups.py, tools): the original's 18 icons over
 * the map. Nothing on it moves, so it is drawn only when the choice changes.
 */
#ifndef TOOLVIEW_H
#define TOOLVIEW_H

#include "types.h"
#include "graphics.h"

/* Loads the icons, after text_init (text.h). Returns 0, or a negative error
   with *what naming the file that failed. */
Err tv_init(const char **what);

/* Draws the screen with this tool chosen. whole: the map has just been drawn
   on this bitmap, and what is seen of it around the panel gets darker. */
void tv_draw(Item bitmap, int whole, int tool, const char *name,
             const char *price);

/* The tool in the row above (by -1) or below (1) that is nearest to this one,
   round to the other end. */
int tv_beside(int tool, int by);

#endif
