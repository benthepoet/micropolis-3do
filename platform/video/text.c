/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 3DO text (text.h).
 *
 * hud.font (tools/ui/hudfont.py) has 10 words for each character from space
 * on: its width, and its 9 rows from the top bit on. Width 0: there is none.
 */
#include "text.h"

#include "blockfile.h"
#include "mem.h"
#include "string.h"
#include "stdio.h"

#define FIRST 32
#define CHARS 95

#define FLAGS (CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | \
               CCB_LDPRS | CCB_LDPPMP | CCB_LDPLUT | CCB_CCBPRE | \
               CCB_YOXY | CCB_ACW | CCB_ACCW | CCB_ACE | CCB_USEAV | CCB_NOBLK)

static const u32 *font;

Err text_init(const char **what)
{
    s32 size;

    *what = "m1/hud.font";
    font = (const u32 *)LoadFile("m1/hud.font", &size, MEMTYPE_ANY);
    if (font == NULL || size != CHARS * (TX_ROWS + 1) * 4)
        return -1;
    *what = "";
    return 0;
}

void text_colour(Text *t, int colour)
{
    t->colours[0] = (u32)colour;     /* and see-through, in the high half */
}

void text_place(Text *t, int x, int y, int side, int colour)
{
    CCB *c = &t->cel;

    memset(t, 0, sizeof *t);
    t->x = x;
    t->side = side;
    text_colour(t, colour);
    c->ccb_Flags = FLAGS;
    c->ccb_SourcePtr = (CelData *)t->bits;
    c->ccb_PLUTPtr = t->colours;
    c->ccb_YPos = (Coord)(y * 65536L);
    c->ccb_HDX = 1 << 20;
    c->ccb_VDY = 1 << 16;
    c->ccb_PIXC = 0x1F001F00;
    c->ccb_PRE0 = PRE0_BPP_1 |
                  ((TX_ROWS - PRE0_VCNT_PREFETCH) << PRE0_VCNT_SHIFT);
    c->ccb_Height = TX_ROWS;
}

const u32 *text_glyph(int ch)
{
    const u32 *g;

    if (ch < FIRST || ch >= FIRST + CHARS)
        ch = '?';
    g = font + (ch - FIRST) * (TX_ROWS + 1);
    return g[0] != 0 ? g : font + ('?' - FIRST) * (TX_ROWS + 1);
}

void text_write(Text *t, const char *s)
{
    u32 *bits = t->bits;
    CCB *c = &t->cel;
    int x = 0, r;

    if (strcmp(s, t->shown) == 0)
        return;
    sprintf(t->shown, "%.47s", s);
    s = t->shown;
    memset(bits, 0, sizeof t->bits);
    for (; *s != 0; s++) {
        const u32 *g = text_glyph((unsigned char)*s);
        int w = (int)g[0], at = x / 32, shift = x % 32;

        if (x + w > TX_X1 - TX_X0)
            break;
        for (r = 0; r < TX_ROWS; r++) {
            u32 row = g[1 + r];

            bits[r * TX_WORDS + at] |= row >> shift;
            if (shift + w > 32)
                bits[r * TX_WORDS + at + 1] |= row << (32 - shift);
        }
        x += w + 1;
    }
    x--;                             /* the last one's blank column */
    c->ccb_Width = x > 0 ? x : 0;
    if (x <= 0)
        return;
    c->ccb_PRE1 = PRE1_TLLSB_PDC0 |
                  ((TX_WORDS - PRE1_WOFFSET_PREFETCH) << PRE1_WOFFSET8_SHIFT) |
                  ((x - PRE1_TLHPCNT_PREFETCH) << PRE1_TLHPCNT_SHIFT);
    c->ccb_XPos = (Coord)((t->x - (t->side == TX_LEFT ? 0 :
                                   t->side == TX_MIDDLE ? x / 2 : x)) *
                          65536L);
}
