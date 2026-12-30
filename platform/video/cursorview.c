/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 3DO cursor.
 *
 * As tools/ui/mockups.py draws it (cursor): 2 pixels of white, one of them
 * outside the tiles, and a pixel of black around that, so it shows on any
 * ground. Each is four cels of one stretched pixel (citymap.c), in the same
 * list as the map (docs/DRAWING.md, section 3).
 */
#include "cursorview.h"

#define FLAGS (CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | \
               CCB_LDPRS | CCB_LDPPMP | CCB_CCBPRE | CCB_YOXY | CCB_ACW | \
               CCB_ACCW | CCB_ACE | CCB_BGND | CCB_NOBLK)

/* mockups.py's BLACK, WHITE and YELLOW. A row is at least two words. */
static u32 black[2] = { MakeRGB15(1, 1, 1) << 16, 0 };
static u32 white[2] = { MakeRGB15(30, 30, 30) << 16, 0 };
static u32 yellow[2] = { MakeRGB15(31, 27, 10) << 16, 0 };
static CCB cels[8];

void cv_init(void)
{
    int i;

    for (i = 0; i < 8; i++) {
        CCB *c = &cels[i];

        c->ccb_Flags = FLAGS;
        c->ccb_NextPtr = i < 7 ? c + 1 : NULL;
        c->ccb_SourcePtr = (CelData *)(i < 4 ? black : white);
        c->ccb_PIXC = 0x1F001F00;
        c->ccb_PRE0 = PRE0_LINEAR | PRE0_BPP_16;
        c->ccb_PRE1 = PRE1_TLLSB_PDC0;
        c->ccb_Width = 1;
        c->ccb_Height = 1;
    }
    cels[7].ccb_Flags |= CCB_LAST;
}

static void bar(CCB *c, int x, int y, int w, int h)
{
    c->ccb_XPos = (Coord)(x * 65536L);
    c->ccb_YPos = (Coord)(y * 65536L);
    c->ccb_HDX = (s32)w << 20;
    c->ccb_VDY = (s32)h << 16;
}

static void frame(CCB *c, int x, int y, int size, int thick)
{
    bar(&c[0], x, y, size, thick);
    bar(&c[1], x, y + size - thick, size, thick);
    bar(&c[2], x, y, thick, size);
    bar(&c[3], x + size - thick, y, thick, size);
}

CCB *cv_cels(CCB *list, int x, int y, int size, int lit)
{
    CCB *last = list;
    int i;

    frame(&cels[0], x - 2, y - 2, size + 4, 1);
    frame(&cels[4], x - 1, y - 1, size + 2, 2);
    for (i = 4; i < 8; i++)
        cels[i].ccb_SourcePtr = (CelData *)(lit ? yellow : white);
    if (list == NULL)
        return cels;
    while (!(last->ccb_Flags & CCB_LAST))
        last = last->ccb_NextPtr;
    last->ccb_Flags &= ~CCB_LAST;
    last->ccb_NextPtr = cels;
    return list;
}
