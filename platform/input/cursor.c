/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README.
 *
 * The core's ToolDrag fills in the tiles between two points itself, and calls
 * the tool once for a step of one tile. So a drag a tile at a time touches
 * the tiles the cursor crossed, in that order. inputcheck.py holds this
 * against the golden traces. */
#include "../play/live.h"
#include "cursor.h"

/* In blanks: how long the D-pad is held before it repeats, then between two
 * steps, and between two once it was held for long. A drag stays slow. */
#define FIRST 14
#define STEP 4
#define LONG 60
#define FAST_STEP 2

/* L and R go through the tools in the order of the tools' screen
 * (tools/ui/mockups.py, TOOL_ROWS). */
static const signed char order[CU_TOOLS] = {
    0, 1, 2, 3, 5, 13, 9, 8, 6, 7, 4, 10, 11, 12, 14, 15, 16, 17
};

void
cu_start(Cursor *c, int x, int y)
{
    c->x = x;
    c->y = y;
    c->tool = CU_FIRST_TOOL;
    c->building = 0;
    c->held = c->wait = 0;
}

int
cu_take(Cursor *c, int tool, CursorAsk ask)
{
    if (c->building || !ask(LIVE_TOOL, tool))
        return 0;
    c->tool = tool;
    return 1;
}

int
cu_release(Cursor *c, CursorAsk ask)
{
    if (c->building && ask(LIVE_UP, LIVE_AT(c->x, c->y)))
        c->building = 0;
    return !c->building;
}

static void
next_tool(Cursor *c, int by, CursorAsk ask)
{
    int i = 0;

    while (order[i] != c->tool)
        i++;
    cu_take(c, order[(i + by + CU_TOOLS) % CU_TOOLS], ask);
}

static void
step(Cursor *c, unsigned buttons, CursorAsk ask)
{
    int x = c->x, y = c->y;

    if ((buttons & CU_LEFT) && x > 0)
        x--;
    if ((buttons & CU_RIGHT) && x < LIVE_TILES_X - 1)
        x++;
    if ((buttons & CU_UP) && y > 0)
        y--;
    if ((buttons & CU_DOWN) && y < LIVE_TILES_Y - 1)
        y++;
    if (x == c->x && y == c->y)
        return;
    if (c->building && !ask(LIVE_DRAG, LIVE_AT(x, y)))
        return;
    c->x = x;
    c->y = y;
}

void
cu_buttons(Cursor *c, unsigned buttons, int blanks, CursorAsk ask)
{
    unsigned pressed = buttons & ~c->old;
    unsigned way = buttons & (CU_LEFT | CU_RIGHT | CU_UP | CU_DOWN);

    c->old = buttons;
    if (!(buttons & CU_USE) && !cu_release(c, ask)) {
        c->old |= CU_USE;
        return;
    }
    if (pressed & CU_PREV)
        next_tool(c, -1, ask);
    else if (pressed & CU_NEXT)
        next_tool(c, 1, ask);
    if (pressed & CU_USE) {
        c->building = ask(LIVE_DOWN, LIVE_AT(c->x, c->y));
        /* Not taken: it is still to be pressed. */
        if (!c->building)
            c->old &= ~(unsigned)CU_USE;
    }
    if (way == 0) {
        c->held = 0;
        return;
    }
    if (c->held == 0) {
        step(c, way, ask);
        c->held = 1;
        c->wait = FIRST;
        return;
    }
    if (c->held < LONG)
        c->held += blanks;
    for (c->wait -= blanks; c->wait <= 0;
         c->wait += c->held >= LONG && !c->building ? FAST_STEP : STEP)
        step(c, way, ask);
}
