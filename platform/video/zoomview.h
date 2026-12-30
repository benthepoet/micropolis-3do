/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 3DO zoomed-out map view: the 120x100 tile map at 8x8 pixels a tile, so
 * 40 by 30 tiles on the screen, scrolled to any pixel position.
 */
#ifndef ZOOMVIEW_H
#define ZOOMVIEW_H

#include "types.h"
#include "graphics.h"
#include "mapview.h"

struct Anim;
struct Overlay;

/* As mapview.h's, in this view's pixels: 960 by 800 for the map. */
#define ZV_MIN_SX (-MV_MARGIN)
#define ZV_MIN_SY (-MV_MARGIN)
#define ZV_MAX_SX (MV_WORLD_X * 8 - MV_SCREEN_W + MV_MARGIN)    /* 656 */
#define ZV_MAX_SY (MV_WORLD_Y * 8 - MV_SCREEN_H + MV_MARGIN)    /* 576 */

/* Loads the tile set from disc, to be drawn as a says (anim.h: after
   anim_init). Returns 0, or a negative error with *what naming the file that
   failed. */
Err zv_init(const struct Anim *a, const char **what);

/* Draws the view of map (as mv_draw's) whose top left corner is this
   view's map pixel (sx, sy) into bitmap: tiles as a says at this frame, with
   bolts on unpowered buildings if bolts isn't 0, and the overlay o (overlay.h),
   whose areas it reads itself, or NULL; and then the cels of more, a list
   whose last has CCB_LAST set, or NULL. sx and sy may be in ZV_MIN_SX..ZV_MAX_SX and
   ZV_MIN_SY..ZV_MAX_SY, or as far past the map's top and bottom as the HUD's
   bars reach (bars.h); outside the map the screen is black. */
void zv_draw(Item bitmap, const unsigned short *map, const struct Anim *a,
             int frame, int bolts, struct Overlay *o, CCB *more, int sx,
             int sy);

#endif
