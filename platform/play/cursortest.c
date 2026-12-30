/* SPDX-License-Identifier: GPL-3.0-or-later */
/* cursor.c on the PC, with random buttons and a city that refuses requests, as
 * the disc's queue does when it is full. Whatever is refused, what the city
 * was told must stay a mouse's: a press where the cursor is, steps of one
 * tile, and a release where the drag ended, with one tool all through. And
 * the cursor must be where the city was told, and show what it was told. */
#include <stdio.h>
#include <stdlib.h>

#include "live.h"
#include "../input/cursor.h"

static int down, x, y, tool;         /* what the city was told */
static unsigned buttons;
static int refusing, refused[4], took[4];
static int failed;

static void
fail(const char *what)
{
    if (failed++ < 5)
        printf("cursortest: %s\n", what);
}

static int
ask(int kind, int arg)
{
    int tx = arg / LIVE_TILES_Y, ty = arg % LIVE_TILES_Y;

    if (kind < LIVE_TOOL || kind > LIVE_UP) {
        fail("a request that isn't a tool's");
        return 1;
    }
    if (refusing && rand() % 100 < refusing) {
        refused[kind - LIVE_TOOL]++;
        return 0;
    }
    took[kind - LIVE_TOOL]++;
    switch (kind) {
    case LIVE_TOOL:
        if (down)
            fail("a tool taken during a drag");
        tool = arg;
        break;
    case LIVE_DOWN:
        if (down)
            fail("pressed twice");
        down = 1;
        x = tx;
        y = ty;
        break;
    case LIVE_DRAG:
        if (!down || abs(tx - x) > 1 || abs(ty - y) > 1 ||
            (tx == x && ty == y))
            fail("a drag that isn't a step of one tile");
        if (!(buttons & CU_USE))
            fail("a drag with A up");
        x = tx;
        y = ty;
        break;
    case LIVE_UP:
        if (!down || tx != x || ty != y)
            fail("released somewhere else");
        down = 0;
        break;
    }
    return 1;
}

int
main(void)
{
    static const int rate[4] = { 0, 20, 60, 95 };
    Cursor c = { 0, 0, 0, 0, 0, 0, 0 };
    long n;
    int i;

    srand(1);
    tool = CU_FIRST_TOOL;
    cu_start(&c, 60, 50);
    for (n = 0; n < 2000000L; n++) {
        if (n % 1000 == 0)
            refusing = rate[rand() % 4];
        /* Each button changes now and then, so that most are held. */
        for (i = 1; i <= CU_NEXT; i <<= 1)
            if (rand() % 12 == 0)
                buttons ^= (unsigned)i;
        if (rand() % 200 == 0)
            cu_release(&c, ask);
        else
            cu_buttons(&c, buttons, 2 + rand() % 3, ask);
        if (c.building != down || c.tool != tool)
            fail("the cursor shows something else than the city was told");
        if (down && (c.x != x || c.y != y))
            fail("the cursor is where the city wasn't told");
        if (c.x < 0 || c.x >= LIVE_TILES_X || c.y < 0 || c.y >= LIVE_TILES_Y)
            fail("the cursor is off the map");
        /* Nothing refused: A up is a release, whatever happened before. And
         * a press that was refused comes through while A stays down. */
        if (n % 1000 == 999) {
            refusing = 100;
            cu_buttons(&c, 0, 2, ask);
            cu_buttons(&c, CU_USE, 2, ask);
            refusing = 0;
            cu_buttons(&c, CU_USE, 2, ask);
            if (!down)
                fail("a refused press was forgotten");
            refusing = 100;
            cu_buttons(&c, 0, 2, ask);
            refusing = 0;
            cu_buttons(&c, 0, 2, ask);
            if (down)
                fail("a refused release was forgotten");
            cu_buttons(&c, buttons, 2, ask);
        }
    }
    for (i = 0; i < 4; i++)
        if (refused[i] < 1000 || took[i] < 1000)
            fail("too few of some request");
    if (!failed)
        printf("cursortest: %ld calls, %d requests refused, OK\n", n,
               refused[0] + refused[1] + refused[2] + refused[3]);
    return failed != 0;
}
