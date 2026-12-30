/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Writes what platform/video/overlay.c makes of every map value and every
 * area value, for each map. tools/m1/overlays.py compares that with the
 * original's source: the cities of the other checks don't have every tile.
 *
 * To stdout, for each map: 65,536 lines of ov_tile's result, with a plain
 * colour as 10000 and the colour; and then a line for each area value from
 * FIRST to LAST: the tint's colour, or -1. */
#include <stdio.h>
#include <string.h>

#include "../video/overlay.h"

#define FIRST (-400)
#define LAST 400

int
main(void)
{
    static unsigned char bytes[OV_W * OV_H];
    static short cells[15 * OV_CELL_H];
    static Overlay o;
    OvData data;
    int kind, v;

    data.density = data.traffic = data.pollution = data.crime = data.land =
        bytes;
    data.growth = data.fire = data.police = cells;
    for (kind = 0; kind < OV_COUNT; kind++) {
        ov_set(&o, kind, &data);
        for (v = 0; v < 65536; v++) {
            int t = o.filters ? ov_tile(&o, v) : -1;

            printf("%d\n", t < OV_SOLID ? t : 10000 + ov_solids[t - OV_SOLID]);
        }
        for (v = FIRST; v <= LAST; v++) {
            int tint;

            memset(bytes, v & 255, sizeof bytes);
            cells[OV_CELL_H] = (short)v;        /* the tiles from (8, 0) */
            ov_look(&o, 8, 0, 10, 2);
            tint = o.tints[4][0];
            printf("%d\n", tint ? (int)ov_colours[tint] : -1);
        }
    }
    return 0;
}
