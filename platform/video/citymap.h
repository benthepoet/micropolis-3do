/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 3DO city map: a screen with the whole 120x100 map at 2x2 pixels a tile, and
 * a box around what the view shows. The design is docs/INTERFACE.md's, screen
 * 17. It can be any of the original's special maps (overlay.h).
 */
#ifndef CITYMAP_H
#define CITYMAP_H

#include "types.h"
#include "graphics.h"
#include "overlay.h"

/* Loads its art from disc. Returns 0, or a negative error with *what naming
   what failed. */
Err cm_init(const char **what);

/* Makes the picture of map (as mv_draw's) that o says. Neither the map nor
   the areas may change meanwhile. o isn't NULL. It is done once each time the
   screen opens or shows another map. */
void cm_read(const unsigned short *map, Overlay *o);

/* Then the chalk's lines over that picture (chalkview.h). */
void cm_chalk(const unsigned char *chalk);

/* Draws that picture into bitmap, with a box around the w by h pixels at
   (x, y) of it. The box may reach a little past the picture. whole isn't 0:
   everything around it too, which stays the same after that. */
void cm_draw(Item bitmap, int whole, int x, int y, int w, int h);

#endif
