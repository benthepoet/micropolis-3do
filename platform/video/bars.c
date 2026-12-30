/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The HUD's bars, for what is behind them (bars.h).
 */
#include "bars.h"

#define FLAGS (CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | \
               CCB_LDPRS | CCB_LDPPMP | CCB_CCBPRE | CCB_YOXY | CCB_ACW | \
               CCB_ACCW | CCB_ACE | CCB_BGND | CCB_NOBLK)

int bars_top, bars_bottom;

int bars_cut(int y, int h, int *dark)
{
    *dark = 0;
    if (bars_top && y < BARS_TOP) {
        *dark = 1;
        return y + h <= BARS_TOP + BARS_LINE ? h : BARS_TOP - y;
    }
    if (bars_bottom) {
        if (y >= BARS_BOTTOM - BARS_LINE)
            *dark = 1;
        else if (y + h > BARS_BOTTOM)
            return BARS_BOTTOM - y;
    }
    return h;
}

CCB *bars_join(CCB *list, CCB *more)
{
    CCB *last = list;

    if (list == NULL)
        return more;
    if (more == NULL)
        return list;
    while (!(last->ccb_Flags & CCB_LAST))
        last = last->ccb_NextPtr;
    last->ccb_Flags &= ~CCB_LAST;
    last->ccb_NextPtr = more;
    return list;
}

void bars_plain(CCB *c, u32 *colour)
{
    c->ccb_Flags = FLAGS;
    c->ccb_NextPtr = NULL;
    c->ccb_SourcePtr = (CelData *)colour;
    c->ccb_HDY = c->ccb_VDX = c->ccb_HDDX = c->ccb_HDDY = 0;
    c->ccb_PIXC = 0x1F001F00;
    c->ccb_PRE0 = PRE0_LINEAR | PRE0_BPP_16;
    c->ccb_PRE1 = PRE1_TLLSB_PDC0;   /* two words a row, one pixel */
    c->ccb_Width = 1;
    c->ccb_Height = 1;
}

void bars_stretch(CCB *c, int x, int y, int w, int h)
{
    c->ccb_XPos = (Coord)(x * 65536L);
    c->ccb_YPos = (Coord)(y * 65536L);
    c->ccb_HDX = (s32)w << 20;
    c->ccb_VDY = (s32)h << 16;
}

CCB *bars_back(CCB *list)
{
    static u32 colour[2] = { (u32)BARS_REST << 16, 0 };
    static CCB back[2];

    if (bars_bottom) {
        bars_plain(&back[1], colour);
        bars_stretch(&back[1], 0, BARS_BOTTOM, 320, 240 - BARS_BOTTOM);
        back[1].ccb_NextPtr = list;
        list = &back[1];
    }
    if (bars_top) {
        bars_plain(&back[0], colour);
        bars_stretch(&back[0], 0, 0, 320, BARS_TOP);
        back[0].ccb_NextPtr = list;
        list = &back[0];
    }
    return list;
}
