/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The chalk's lines (chalk.h), over the map and its sprites.
 */
#ifndef CHALKVIEW_H
#define CHALKVIEW_H

#include "types.h"
#include "graphics.h"
#include "chalk.h"

/* Returns 0, or -1 without the memory for it. */
Err ck_init(void);

/* The lines for a view at (sx, sy), of tiles of 16 or 8 pixels, joined to
 * list, which they cover. */
CCB *ck_cels(CCB *list, const Chalk *chalk, int sx, int sy, int tile);
#endif
