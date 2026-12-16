/* SPDX-License-Identifier: GPL-3.0-or-later */
/* For check.sh: one number for what every tile of a map shows at all the
 * display's frames (anim.h), so that the 3DO's build of it can be compared
 * with the PC's. It goes over the map as it is, then over a copy with every
 * building's power the other way round and a fire on every 11th tile. */
#ifndef ANIMSUM_H
#define ANIMSUM_H
#include "../video/anim.h"

static unsigned long
anim_sum(const unsigned short *map)
{
    static unsigned short other[12000];
    unsigned long sum = 0;
    int pass, f, i;

    for (i = 0; i < 12000; i++)
        other[i] = (unsigned short)(i % 11 == 0 ? 0x800 + 56 + i % 8
                                                : map[i] ^ 0x8000);
    for (pass = 0; pass < 2; pass++) {
        for (f = 0; f < ANIM_FRAMES; f++) {
            const unsigned short *now = anim.frames[f];

            for (i = 0; i < 12000; i++) {
                int v = map[i];

                v = ANIM_SHOWN(&anim, now, map, v, i / 100, i % 100, f);
                sum = (sum * 31UL + (unsigned long)(v & 0xFFFF)) & 0xFFFFFFFFUL;
            }
        }
        map = other;
    }
    return sum;
}

#endif
