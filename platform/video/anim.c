/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README.
 *
 * Tile animation on the display's own clock, so that it runs evenly however
 * long the simulation's steps are. Display only: the map isn't touched, and
 * animateTiles still runs once a step.
 *
 * The simulation's table, aniTile, gives each tile's next frame. Its loops
 * are all 4 or 8 tiles long. Every tile of a loop shows the same frame here:
 * the loop's lowest tile at frame 0. Tiles that aren't in a loop (the small
 * explosion, and buildings about to start smoking) show what the map has. */
#include "anim.h"

extern short aniTile[];

unsigned short anim_frames[ANIM_FRAMES][1024];

void
anim_init(void)
{
    int t, n, f, low, at;

    for (t = 0; t < 1024; t++) {
        low = at = t;
        for (n = 0; n < ANIM_FRAMES; n++) {
            at = aniTile[at];
            if (at < low)
                low = at;
            if (at == t)
                break;
        }
        if (n == ANIM_FRAMES)
            low = t;            /* not in a loop */
        at = low;
        for (f = 0; f < ANIM_FRAMES; f++) {
            anim_frames[f][t] = (unsigned short)at;
            if (n != ANIM_FRAMES)
                at = aniTile[at];
        }
    }
}
