/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 3DO cursor.
 *
 * As tools/ui/mockups.py draws it (cursor): 2 pixels of white, one of them
 * outside the tiles, and a pixel of black around that, so it shows on any
 * ground. Each is four cels of one stretched pixel (citymap.c), in the same
 * list as the map (docs/DRAWING.md, section 3). Behind the HUD's bars it is
 * darker, as the map is (bars.h).
 */
#include "cursorview.h"
#include "bars.h"

/* mockups.py's BLACK, WHITE and YELLOW, and the same behind a bar. */
static u32 colours[3][2][2] = {
    { { MakeRGB15(1, 1, 1) << 16, 0 } },
    { { MakeRGB15(30, 30, 30) << 16, 0 } },
    { { MakeRGB15(31, 27, 10) << 16, 0 } }
};
/* 8 sides, and each bar's edge can cut one. */
static CCB cels[8 * 3];
static int used;

void cv_init(void)
{
    int i;

    for (i = 0; i < 3; i++)
        colours[i][1][0] = BARS_DARK(colours[i][0][0]) & 0xFFFF0000UL;
    for (i = 0; i < 8 * 3; i++)
        bars_plain(&cels[i], colours[0][0]);
}

static void side(int x, int y, int w, int h, int colour)
{
    int rows, dark;

    for (; h > 0; h -= rows, y += rows) {
        CCB *c = &cels[used++];

        rows = bars_cut(y, h, &dark);
        bars_stretch(c, x, y, w, rows);
        c->ccb_SourcePtr = (CelData *)colours[colour][dark];
        c->ccb_Flags &= ~CCB_LAST;
        c->ccb_NextPtr = c + 1;
    }
}

static void frame(int x, int y, int size, int thick, int colour)
{
    side(x, y, size, thick, colour);
    side(x, y + size - thick, size, thick, colour);
    side(x, y, thick, size, colour);
    side(x + size - thick, y, thick, size, colour);
}

CCB *cv_cels(CCB *list, int x, int y, int size, int lit)
{
    used = 0;
    frame(x - 2, y - 2, size + 4, 1, 0);
    frame(x - 1, y - 1, size + 2, 2, lit ? 2 : 1);
    cels[used - 1].ccb_NextPtr = NULL;
    cels[used - 1].ccb_Flags |= CCB_LAST;
    return bars_join(list, cels);
}
