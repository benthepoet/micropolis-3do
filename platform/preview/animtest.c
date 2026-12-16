/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README.
 *
 * Checks platform/video/anim.c on the PC: the loops against aniTile, and the
 * factories' smoke after the port's own SetSmoke has been at the map, with
 * power on, off and on again. Linked with core/, and with city.c for its
 * stand-ins. */
#include <stdio.h>
#include <stdlib.h>
#include "../../core/sim.h"
#include "../video/anim.h"

extern short aniTile[];

int SeedValue(void) { return 1; }
void *MemAllocZero(int size) { return calloc(1, (size_t)size); }
void *MemAlloc(int size) { return malloc((size_t)size); }
void MemFree(void *p) { free(p); }

static int bad;

static void
want(const char *what, int n, int got, int expected)
{
    if (got == expected)
        return;
    printf("animtest: %s %d: %d, not %d\n", what, n, got, expected);
    bad = 1;
}

static int
shows(int x, int y, int frame)
{
    const unsigned short *map = (const unsigned short *)Map[0];

    return ANIM_SHOWN(&anim, anim.frames[frame], map, map[x * WORLD_Y + y],
                      x, y, frame) & LOMASK;
}

int
main(void)
{
    /* Centre, then both places: x, y, chimney, smoke. Worked out from the
     * tile art: each chimney with the smoke that joins on to it. */
    static const short f[4][9] = {
        { 643, 1, -1, 641, 884, 1, 0, 644, 888 },
        { 652, 0, -1, 649, 892, 1, -1, 650, 896 },
        { 679, 0, -1, 676, 900, 1, -1, 677, 904 },
        { 688, 1, -1, 686, 908, 1, 0, 689, 912 }
    };
    static const int px[] = { 1, 50, WORLD_X - 2 };
    static const int py[] = { 1, 50, WORLD_Y - 2 };
    int t, i, j, k, n, power, frame;

    initMapArrays();
    anim_init();

    for (t = 0; t < 1024; t++) {
        for (i = 0, j = t; i < 8; i++)
            if ((j = aniTile[j]) == t)
                break;
        for (frame = 0; frame < 8; frame++)
            if (i < 8)
                want("next frame of", t, anim.frames[(frame + 1) & 7][t],
                     aniTile[anim.frames[frame][t]]);
            else
                want("not a loop", t, anim.frames[frame][t], t);
    }

    for (n = 0; n < 4; n++)
        for (i = 0; i < 9; i++) {
            int x = px[i / 3], y = py[i % 3];

            for (j = 0; j < WORLD_X * WORLD_Y; j++)
                Map[0][j] = 0;
            for (j = 0; j < 9; j++)
                Map[x - 1 + j % 3][y - 1 + j / 3] =
                    (short)((f[n][0] - 4 + j) | CONDBIT | BURNBIT);
            /* As built, then on, off, on. */
            for (k = 0; k < 5; k++) {
                power = k == 1 || k == 2 || k == 4;
                Map[x][y] = (short)(f[n][0] | ZONEBIT | CONDBIT | BURNBIT |
                                    (power ? PWRBIT : 0));
                SMapX = (short)x;
                SMapY = (short)y;
                CChr = Map[x][y];
                CChr9 = (short)(CChr & LOMASK);
                if (k > 0)
                    SetSmoke(power);
                for (frame = 0; frame < 8; frame++)
                    for (j = 1; j < 9; j += 4)
                        want("factory", f[n][0],
                             shows(x + f[n][j], y + f[n][j + 1], frame),
                             power ? f[n][j + 3] + (frame & 3) : f[n][j + 2]);
                animateTiles();
            }
        }

    for (t = 0; t < 1024; t++)
        if (anim.chimney[t] && t < ANIM_LOW_CHIMNEY)
            want("chimney below", ANIM_LOW_CHIMNEY, t, 0);

    if (!bad)
        printf("animtest: OK\n");
    return bad;
}
