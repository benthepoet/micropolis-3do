/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * What the screens over the map are made of: lists of cels, frames, half-dark
 * areas, and a row of button hints (mockups.py's keys).
 */
#ifndef PANELS_H
#define PANELS_H

#include "text.h"

/* Puts c after last, which is NULL for the first. Returns c. */
CCB *pn_link(CCB *last, CCB *c);
/* A frame inside those w by h pixels, from 4 cels of bars_plain's. */
void pn_frame(CCB *c, int x, int y, int w, int h, int thick);
/* Once: c makes w by h pixels half as bright. It mixes with the screen, which
 * is slow (docs/DRAWING.md). */
void pn_shade(CCB *c, int x, int y, int w, int h);

#define KEYS_MOST 3

typedef struct Keys {
    int n;
    CCB box[KEYS_MOST];
    Text text[2 * KEYS_MOST];
} Keys;

/* words: n buttons, each followed by what it does. After text_init. */
void keys_place(Keys *k, int y, const char *const *words, int n);
/* Links them after last, and returns the last of them. */
CCB *keys_add(Keys *k, CCB *last);

#endif
