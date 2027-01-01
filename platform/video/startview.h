/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 3DO title, Start screen, its list of cities, and a scenario's briefing. The
 * design is docs/INTERFACE.md's, screens 00 to 02 and 18.
 *
 * Their pictures are files that tools/ui/startart.py makes. The caller loads
 * them and keeps them for as long as it draws them.
 */
#ifndef STARTVIEW_H
#define STARTVIEW_H

#include "types.h"
#include "graphics.h"

/* A picture's file: 5 words, 16 colours, and the pixels. */
typedef struct Picture {
    u32 w, h, x, y, bits;
    u32 colours[8];
    u32 pixels[1];
} Picture;

/* After text_init and cm_init. Returns 0, or a negative error with *what
 * naming what failed. */
Err sp_init(const char **what);

/* Whether size bytes at p are such a file. */
int sp_whole(const Picture *p, long size);

/* Makes the small picture of map (as mv_draw's), for sp_list. Not while that
 * draws it. */
void sp_small(const unsigned short *map);

void sp_title(Item bitmap, const Picture *title);

typedef struct SpList {
    const Picture *back;
    int cities;                      /* 1: the list of cities, not Start */
    int row;                         /* the chosen one, from 0 */
    int level;                       /* 0 to 2, on Start */
    int small;                       /* sp_small's picture is the row's */
    int way_back;                    /* Start: there is a game to go back to */
    const char *error;               /* or "" */
} SpList;

void sp_list(Item bitmap, const SpList *l);

/* A notice over what is on the bitmap, which gets darker. What is 0 in it, black, is
 * see-through. */
void sp_over(Item bitmap, const Picture *notice);

/* The briefing over the scenario's map. */
void sp_brief(Item bitmap, const Picture *brief, const unsigned short *map);

#endif
