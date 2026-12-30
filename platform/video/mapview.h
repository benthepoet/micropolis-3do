/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 3DO map view: draws the 120x100 tile map at 16x16 pixels a tile,
 * scrolled to any pixel position, as one list of tile cels.
 */
#ifndef MAPVIEW_H
#define MAPVIEW_H

#include "types.h"
#include "graphics.h"

struct Anim;
struct Overlay;

#define MV_WORLD_X 120
#define MV_WORLD_Y 100
#define MV_SCREEN_W 320
#define MV_SCREEN_H 240
/* The view may scroll MV_MARGIN pixels past each edge of the map, where
   the screen is black, so the edge tiles can be brought inside a CRT's
   overscan (PR #7 measured up to about 12 px hidden on the owner's TV). */
#define MV_MARGIN 16
#define MV_MIN_SX (-MV_MARGIN)
#define MV_MIN_SY (-MV_MARGIN)
#define MV_MAX_SX (MV_WORLD_X * 16 - MV_SCREEN_W + MV_MARGIN)   /* 1616 */
#define MV_MAX_SY (MV_WORLD_Y * 16 - MV_SCREEN_H + MV_MARGIN)   /* 1376 */

/* Loads the tile set from disc. Returns 0, or a negative error with
   *what naming the file that failed. */
Err mv_init(const char **what);

/* From now on mv_draw shows tiles as a says (anim.h), at this frame. NULL,
   as at the start: as the map has them. */
void mv_animate(const struct Anim *a, int frame);

/* From now on mv_draw shows a lightning bolt on every building without
   power (on not 0), as the original does half of the time, or doesn't. */
void mv_blink(int on);

/* From now on mv_draw shows the map as o says (overlay.h), and reads its areas
   itself. NULL, as at the start: as it is. Only with MV_OVERLAYS defined
   (mapview.c). */
void mv_overlay(struct Overlay *o);

/* From now on mv_draw draws these cels after the map, in the same list:
   the first of a list whose last has CCB_LAST set. NULL, as at the start:
   none. */
void mv_follow(CCB *more);

/* Draws the view of map (Map[x][y] at map[x * MV_WORLD_Y + y]) whose top
   left corner is map pixel (sx, sy) into bitmap. sx and sy may be in
   MV_MIN_SX..MV_MAX_SX and MV_MIN_SY..MV_MAX_SY, or as far past the map's top
   and bottom as the HUD's bars reach (bars.h); outside the map the screen is
   black. */
void mv_draw(Item bitmap, const unsigned short *map, int sx, int sy);

#endif
