/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 3DO map view: draws the 120x100 tile map at 16x16 pixels a tile,
 * scrolled to any pixel position, as one list of tile cels.
 */
#ifndef MAPVIEW_H
#define MAPVIEW_H

#include "types.h"

#define MV_WORLD_X 120
#define MV_WORLD_Y 100
#define MV_SCREEN_W 320
#define MV_SCREEN_H 240
#define MV_MAX_SX (MV_WORLD_X * 16 - MV_SCREEN_W)   /* 1600 */
#define MV_MAX_SY (MV_WORLD_Y * 16 - MV_SCREEN_H)   /* 1360 */

/* Loads the tile set from disc. Returns 0, or a negative error with
   *what naming the file that failed. */
Err mv_init(const char **what);

/* Draws the view of map (Map[x][y] at map[x * MV_WORLD_Y + y]) whose top
   left corner is map pixel (sx, sy) into bitmap. */
void mv_draw(Item bitmap, const unsigned short *map, int sx, int sy);

#endif
