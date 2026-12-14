/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README.
 *
 * Display only: the map isn't touched, and the simulation runs as it did.
 *
 * 1. Tile animation on the display's own clock, so that it runs evenly
 * however long the simulation's steps are. The simulation's table, aniTile,
 * gives each tile's next frame. Its loops are all 4 or 8 tiles long. Every
 * tile of a loop shows the same frame here: the loop's lowest tile at frame
 * 0. Tiles that aren't in a loop (the small explosion) show what the map has.
 *
 * 2. The smoke of four kinds of factory, which have chimneys on two tiles.
 * The original puts both tiles' pictures in the first place, so the second
 * one's shows there (docs/BUG_REGISTER.md, BUG-006). Here each place shows
 * its own: smoke if the factory has power, and the chimney if not. */
#include "anim.h"

#define LOMASK 1023
#define PWRBIT 0x8000
#define WORLD_X 120
#define WORLD_Y 100

extern short aniTile[];

Anim anim;

/* From SetSmoke's tables (s_zone.c): the factory's centre tile; then for its
 * two places, where they are from the centre, the chimney, and the first of
 * the four tiles of its smoke. */
static const struct {
    short centre;
    struct { short dx, dy, still, smoke; } place[2];
} factories[4] = {
    { 643, { { 1, -1, 641, 884 }, { 1, 0, 644, 888 } } },
    { 652, { { 0, -1, 649, 892 }, { 1, -1, 650, 896 } } },
    { 679, { { 0, -1, 676, 900 }, { 1, -1, 677, 904 } } },
    { 688, { { 1, -1, 686, 908 }, { 1, 0, 689, 912 } } }
};

static int
smoke(const Anim *a, const unsigned short *map, int x, int y, int frame)
{
    int v = map[x * WORLD_Y + y], n = a->chimney[v & LOMASK] - 1, i;

    for (i = 0; i < 2; i++) {
        int cx = x - factories[n].place[i].dx;
        int cy = y - factories[n].place[i].dy;
        int centre;

        if (cx < 0 || cy >= WORLD_Y)
            continue;
        centre = map[cx * WORLD_Y + cy];
        if ((centre & LOMASK) == factories[n].centre)
            return centre & PWRBIT ?
                   factories[n].place[i].smoke + (frame & 3) :
                   factories[n].place[i].still;
    }
    /* Not part of a factory: what's left of one. */
    return v & 0x800 ? a->frames[frame & (ANIM_FRAMES - 1)][v & LOMASK] : v;
}

void
anim_init(void)
{
    int t, n, f, i, low, at;

    for (t = 0; t < 1024; t++) {
        anim.chimney[t] = 0;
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
            anim.frames[f][t] = (unsigned short)at;
            if (n != ANIM_FRAMES)
                at = aniTile[at];
        }
    }
    for (n = 0; n < 4; n++)
        for (i = 0; i < 2; i++) {
            anim.chimney[factories[n].place[i].still] = (unsigned char)(n + 1);
            for (f = 0; f < 4; f++)
                anim.chimney[factories[n].place[i].smoke + f] =
                    (unsigned char)(n + 1);
        }
    anim.smoke = smoke;
}
