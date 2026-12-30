/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The controller as the original's mouse (PORT_PLAN, "Input and tools"): a
 * cursor that stands on a tile, the tool in hand, and the button that uses
 * it. What it asks the city for is what the original's window does for a
 * mouse that goes from the middle of one tile to the next: a press, a drag
 * for each tile, a release. Plain C89 with no 3DO calls. */
#ifndef CURSOR_H
#define CURSOR_H

#define CU_LEFT 1
#define CU_RIGHT 2
#define CU_UP 4
#define CU_DOWN 8
#define CU_USE 16                /* A */
#define CU_PREV 32               /* L */
#define CU_NEXT 64               /* R */

#define CU_TOOLS 18
#define CU_FIRST_TOOL 7          /* the bulldozer, as a game starts */

/* Takes one of live.h's requests. Returns 0 if it can't now. */
typedef int (*CursorAsk)(int kind, int arg);

typedef struct Cursor {
    int x, y;                    /* the tile it is on */
    int tool;
    int building;                /* the city was told of a press */
    unsigned old;                /* the buttons last time */
    int held, wait;              /* blanks: the D-pad's (0: up), and to its
                                    next step */
} Cursor;

/* A game has started: the original takes the bulldozer in hand. */
void cu_start(Cursor *c, int x, int y);
/* The buttons that are down now, blanks after the last call. Asks for what
 * they do. If a request isn't taken the cursor waits, so it never goes where
 * the city wasn't told. */
void cu_buttons(Cursor *c, unsigned buttons, int blanks, CursorAsk ask);
/* Takes a tool in hand. Returns 0 if it can't: during a drag, or if ask
 * can't. */
int cu_take(Cursor *c, int tool, CursorAsk ask);
/* The tool after this one (by 1) or before it (-1), as the tools' screen has
 * them. */
int cu_next(int tool, int by);
/* Ends a drag, before anything else covers the map. Returns 0 if it couldn't:
 * try again. */
int cu_release(Cursor *c, CursorAsk ask);

#endif
