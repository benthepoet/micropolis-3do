/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 3DO chalk (chalkview.h).
 *
 * The original draws lines 3 pixels wide in white (w_editor.c,
 * DrawTheOverlay). Here a line reaches a pixel past its last points, so that
 * two that meet leave no gap. A slant has 5 pixels in a row, and a dot has the
 * shape, that an X server gives them. Zoomed out they are 2 pixels wide.
 *
 * Steps in a row, across or down, are one stretched pixel (bars.h). A step at
 * a slant is a small stencil, drawn pixel for pixel.
 */
#include "chalkview.h"
#include "bars.h"
#include "mapview.h"

#include "mem.h"

/* Room for a screen full of slants both ways, but not zoomed out, where four
 * times as many fit. What is over isn't drawn. */
#define MOST 800
#define WHITE MakeRGB15(30, 30, 30)  /* mockups.py's */

#define SLANT_FLAGS (CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | \
                     CCB_LDPRS | CCB_LDPPMP | CCB_LDPLUT | CCB_CCBPRE | \
                     CCB_YOXY | CCB_ACW | CCB_ACCW | CCB_ACE | CCB_USEAV | \
                     CCB_NOBLK)
/* A step at a slant: rows of two words. By zoom, and 1 for left and down. It
 * begins before the line's first pixel by the last number. */
#define ROWS 19
static u32 slants[2][2][ROWS * 2];
static const int rows_of[2] = { 19, 10 }, wide[2] = { 23, 12 }, before[2] = { 2, 1 };
/* A dot, as X fills a circle of 6 pixels. */
static u32 round_dot[6 * 2] = {
    0x10000000UL, 0, 0x7C000000UL, 0, 0x7C000000UL, 0, 0xFC000000UL, 0,
    0x7C000000UL, 0, 0x7C000000UL, 0
};

static u32 white[2][2] = { { (u32)WHITE << 16, 0 } };
static u32 inks[2][1];               /* see-through, and the white */
static CCB *cels;
static int used;

Err ck_init(void)
{
    int zoom, i;

    /* Main memory is short (docs/BUDGETS.md). */
    cels = (CCB *)AllocMem((s32)(MOST * sizeof(CCB)), MEMTYPE_VRAM);
    if (cels == NULL)
        return -1;

    white[1][0] = BARS_DARK(white[0][0]) & 0xFFFF0000UL;
    inks[0][0] = white[0][0] >> 16;
    inks[1][0] = white[1][0] >> 16;
    for (zoom = 0; zoom < 2; zoom++)
        for (i = 0; i < rows_of[zoom]; i++) {
            u32 bits = zoom ? 0xE0000000UL : 0xF8000000UL;

            slants[zoom][0][i * 2] = bits >> i;
            slants[zoom][1][i * 2] = bits >> (rows_of[zoom] - 1 - i);
        }
    return 0;
}

static CCB *next_cel(void)
{
    CCB *c;

    if (used == MOST)
        return NULL;
    c = &cels[used++];
    c->ccb_NextPtr = c + 1;
    return c;
}

static void box(int x, int y, int w, int h)
{
    int rows, dark;

    for (; h > 0; h -= rows, y += rows) {
        CCB *c = next_cel();

        if (c == NULL)
            return;
        rows = bars_cut(y, h, &dark);
        bars_plain(c, white[dark]);
        bars_stretch(c, x, y, w, rows);
        c->ccb_NextPtr = c + 1;
    }
}

static void stencil(int x, int y, const u32 *from, int w, int h)
{
    int rows, dark;

    for (; h > 0; h -= rows, y += rows, from += rows * 2) {
        CCB *c = next_cel();

        if (c == NULL)
            return;
        rows = bars_cut(y, h, &dark);
        c->ccb_Flags = SLANT_FLAGS;
        c->ccb_SourcePtr = (CelData *)from;
        c->ccb_PLUTPtr = inks[dark];
        c->ccb_XPos = (Coord)(x * 65536L);
        c->ccb_YPos = (Coord)(y * 65536L);
        c->ccb_HDX = 1 << 20;
        c->ccb_VDY = 1 << 16;
        c->ccb_HDY = c->ccb_VDX = c->ccb_HDDX = c->ccb_HDDY = 0;
        c->ccb_PIXC = 0x1F001F00;
        c->ccb_PRE0 = PRE0_BPP_1 |
                      ((rows - PRE0_VCNT_PREFETCH) << PRE0_VCNT_SHIFT);
        c->ccb_PRE1 = PRE1_TLLSB_PDC0 |
                      ((2 - PRE1_WOFFSET_PREFETCH) << PRE1_WOFFSET8_SHIFT) |
                      ((w - PRE1_TLHPCNT_PREFETCH) << PRE1_TLHPCNT_SHIFT);
        c->ccb_Width = w;
        c->ccb_Height = rows;
    }
}

CCB *ck_cels(CCB *list, const Chalk *chalk, int sx, int sy, int tile)
{
    const volatile unsigned long *at = chalk->strokes;
    const volatile unsigned long *end = at + chalk->nstrokes;
    int zoom = tile == 8, thick = zoom ? 2 : 3, shift = zoom ? 3 : 4;
    /* From a tile's corner to the first pixel of a line through its middle. */
    int in = zoom ? 3 : 7;

    used = 0;
    for (; at < end; at++) {
        unsigned long s = *at;
        int x = (CK_X(s) << shift) + in - sx, y = (CK_Y(s) << shift) + in - sy;
        int kind = CK_KIND(s), n = CK_STEPS(s), first, last;

        /* What is past its ends is at most 2 pixels before, and up to the
           fifth after. */
        if (y >= MV_SCREEN_H + 2 || y + (n << shift) + 5 <= 0)
            continue;
        if (kind == CK_LEFT_DOWN ?
            x + 5 <= 0 || x - (n << shift) >= MV_SCREEN_W + 2 :
            x >= MV_SCREEN_W + 2 || x + (n << shift) + 5 <= 0)
            continue;
        if (kind == CK_RIGHT)
            box(x, y, (n << shift) + thick, thick);
        else if (kind == CK_DOWN)
            box(x, y, thick, (n << shift) + thick);
        else if (kind == CK_DOT) {
            if (zoom) {
                box(x - 1, y, 4, 2);
                box(x, y - 1, 2, 4);
            } else
                stencil(x - 2, y - 2, round_dot, 6, 6);
        } else {
            /* Only the steps in the screen's rows. */
            first = y + tile + 4 <= 0 ? -(y + 4) >> shift : 0;
            last = (MV_SCREEN_H - 1 - y) >> shift;
            if (last > n - 1)
                last = n - 1;
            for (; first <= last; first++) {
                int down = first << shift;
                int left = (kind == CK_RIGHT_DOWN ? x + down :
                            x - tile - down) - before[zoom];

                if (left < MV_SCREEN_W && left + wide[zoom] > 0)
                    stencil(left, y + down,
                            slants[zoom][kind == CK_LEFT_DOWN], wide[zoom],
                            rows_of[zoom]);
            }
        }
    }
    if (used == 0)
        return list;
    cels[used - 1].ccb_NextPtr = NULL;
    cels[used - 1].ccb_Flags |= CCB_LAST;
    return bars_join(list, cels);
}
