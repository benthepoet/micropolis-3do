/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 3DO cursor: the frame around the tiles a tool would use.
 */
#ifndef CURSORVIEW_H
#define CURSORVIEW_H

#include "types.h"
#include "graphics.h"

void cv_init(void);

/* Puts the frame's cels after list, whose last has CCB_LAST set, or which is
   NULL, and returns the whole list. The frame is around the size by size
   pixels at (x, y) of the screen. lit: yellow, not white. */
CCB *cv_cels(CCB *list, int x, int y, int size, int lit);

#endif
