/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Checks platform/video/zoomview.c on the PC. It keeps tiles from one picture
 * to the next, so what it draws could be out of date. Here random maps
 * change, scroll, animate and blink, and every pixel of every picture must be
 * the one that looking up each tile afresh gives. The overlay changes too,
 * and so do the simulation's arrays under it: its tiles and palettes are what
 * overlay.c says, which playcheck.py checks against the original. The HUD's
 * bars come and go: behind one, everything is darker.
 *
 * The drawing calls are stand-ins (pcstub/). Tiles are random patterns, so a
 * wrong tile shows. zoomview.c reads the map two tiles to a word, the first
 * in the high half as on the 3DO, so its map here has each pair swapped. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../video/zoomview.h"
#include "../video/anim.h"
#include "../video/overlay.h"
#include "../video/bars.h"
#include "../../core/animtab.h"

#define PICTURES 6000
#define BLACK 0x8000                 /* no palette has it */
#define CELLS (MV_WORLD_X * MV_WORLD_Y)

static unsigned short city[CELLS];   /* the map, in order */
static u32 swapped[CELLS / 2];       /* what zoomview.c gets */
static u32 art[960 * 8];
static u32 plut[8];
static unsigned short screen[MV_SCREEN_H][MV_SCREEN_W];
static Anim test_anim;
static Overlay overlay;
static unsigned char bytes[OV_W * OV_H];
static short cells[15 * OV_CELL_H];

static unsigned long state = 1;

static int
pick(int n)
{
    state = (state * 1103515245UL + 12345UL) & 0x7fffffffUL;
    return (int)((state >> 8) % (unsigned long)n);
}

void *
LoadFile(const char *name, s32 *size, u32 type)
{
    int tiles = strstr(name, "tiles8") != NULL;

    (void)type;
    *size = tiles ? (s32)sizeof art : (s32)sizeof plut;
    return tiles ? (void *)art : (void *)plut;
}

void *
AllocMem(s32 size, u32 type)
{
    (void)type;
    return malloc((size_t)size);
}

static void
plot(int x, int y, int v)
{
    if (x >= 0 && x < MV_SCREEN_W && y >= 0 && y < MV_SCREEN_H)
        screen[y][x] = (unsigned short)v;
}

static int most_cels;

static int
colour(const u32 *colours, int i)
{
    return (int)(colours[i / 2] >> (i % 2 ? 0 : 16) & 0xFFFF);
}

/* Two colours evenly mixed, a channel at a time. */
static int
mixed(int a, int b)
{
    return ((a >> 10) + (b >> 10)) / 2 << 10 |
           ((a >> 5 & 31) + (b >> 5 & 31)) / 2 << 5 |
           ((a & 31) + (b & 31)) / 2;
}

void
FillRect(Item bitmap, GrafCon *gc, const Rect *r)
{
    int x, y;

    (void)bitmap;
    (void)gc;
    /* The right and bottom edges aren't filled: the narrower reading. */
    for (y = r->rect_YTop; y < r->rect_YBottom; y++)
        for (x = r->rect_XLeft; x < r->rect_XRight; x++)
            plot(x, y, BLACK);
}

void
DrawCels(Item bitmap, CCB *c)
{
    const u32 *colours = NULL;
    int n = 0;

    (void)bitmap;
    for (;; c = c->ccb_NextPtr) {
        int stride = (int)(c->ccb_PRE1 >> 24) + 2;
        int w = (int)(c->ccb_PRE1 & 0x7ff) + 1;
        int h = (int)(c->ccb_PRE0 >> 6 & 0x3ff) + 1;
        const u32 *row = (const u32 *)c->ccb_SourcePtr;
        int x, y;

        if ((c->ccb_PRE0 & 7) == PRE0_BPP_16) {   /* one pixel, stretched */
            for (y = 0; y < c->ccb_VDY >> 16; y++)
                for (x = 0; x < c->ccb_HDX >> 20; x++)
                    plot(c->ccb_XPos / 65536 + x, c->ccb_YPos / 65536 + y,
                         (int)(row[0] >> 16));
            if (c->ccb_Flags & CCB_LAST)
                return;
            continue;
        }
        if (c->ccb_Flags & CCB_LDPLUT)
            colours = (const u32 *)c->ccb_PLUTPtr;
        if (++n > most_cels)
            most_cels = n;
        for (y = 0; y < h; y++, row += stride)
            for (x = 0; x < w; x++)
                plot(c->ccb_XPos / 65536 + x, c->ccb_YPos / 65536 + y,
                     colour(colours, (int)(row[x / 8] >> (28 - x % 8 * 4) &
                                           15)));
        if (c->ccb_Flags & CCB_LAST)
            return;
    }
}

/* anim.c's, but looking at the map that is in order. */
static int
smoke(const Anim *a, const unsigned short *map, int x, int y, int frame)
{
    (void)a;
    (void)map;
    return anim.smoke(&anim, city, x, y, frame);
}

static void
set(int x, int y, int v)
{
    int at = x * MV_WORLD_Y + y;

    if (x < 0 || y < 0 || x >= MV_WORLD_X || y >= MV_WORLD_Y)
        return;
    city[at] = (unsigned short)v;
    swapped[at / 2] = (u32)city[at & ~1] << 16 | city[at | 1];
}

/* A factory with chimneys, a fire, a building, or any tile. */
static void
change(int x, int y)
{
    static const int centres[4] = { 643, 652, 679, 688 };
    int kind = pick(8), i;

    if (kind == 0) {
        int centre = centres[pick(4)], power = pick(2) << 15;

        for (i = 0; i < 9; i++)
            set(x + i % 3, y + i / 3, (centre - 4 + i) | 0x800 | power |
                (i == 4 ? 0x400 : 0));
    } else if (kind < 3)
        set(x, y, (56 + pick(8)) | 0x800);
    else if (kind == 3)
        set(x, y, 0x400 | pick(960) | pick(2) << 15);
    else if (kind == 4 && x < MV_WORLD_X && y < MV_WORLD_Y)
        set(x, y, city[x * MV_WORLD_Y + y] ^ 0x8000);
    else
        set(x, y, pick(960) | pick(4) << 14 | pick(2) << 11);
}

/* The tint at a tile, by overlay.h's description of the arrays. */
static int
tint(int kind, int tx, int ty)
{
    static const short up[4] = { 50, 100, 150, 200 };
    int v, i;

    if (kind == OV_GROWTH) {
        v = cells[tx / 8 * OV_CELL_H + ty / 8];
        return v > 100 ? 6 : v > 20 ? 5 : v < -100 ? 2 : v < -20 ? 3 : 0;
    }
    if (kind == OV_FIRE || kind == OV_POLICE)
        v = cells[tx / 8 * OV_CELL_H + ty / 8];
    else if (kind >= OV_DENSITY)
        v = bytes[tx / 2 * OV_H + ty / 2] + (kind == OV_POLLUTION ? 10 : 0);
    else
        return 0;
    for (i = 0; i < 4 && v >= up[i]; i++)
        ;
    return i;
}

static int
expected(int x, int y, int frame, int bolts)
{
    int tx = x / 8, ty = y / 8, v, t, c;

    if (x < 0 || y < 0 || tx >= MV_WORLD_X || ty >= MV_WORLD_Y)
        return BLACK;
    v = city[tx * MV_WORLD_Y + ty];
    if (overlay.filters && (t = ov_tile(&overlay, v)) >= 0) {
        if (t >= OV_SOLID)
            return ov_solids[t - OV_SOLID];
    } else if (bolts && (v & 0x400) && !(v & 0x8000))
        t = 827;
    else
        t = ANIM_SHOWN(&anim, anim.frames[frame], city, v, tx, ty, frame) &
            1023;
    c = colour(plut, (int)(art[t * 8 + y % 8] >> (28 - x % 8 * 4) & 15));
    t = tint(overlay.kind, tx, ty);
    return t ? mixed(c, ov_colours[t]) : c;
}

/* Values on every side of each limit are common. */
static int
value(void)
{
    static const short near[8] = { 40, 50, 90, 100, 140, 150, 190, 200 };

    return pick(3) ? near[pick(8)] - pick(2) : pick(256);
}

/* mockups.py's glass, a channel at a time: a quarter of it, and the rest the
 * panel's 3, 4, 7. */
static int
behind(int c)
{
    c = c == BLACK ? 0 : c;
    return ((c >> 10) * 2 / 8 + 3 * 6 / 8) << 10 |
           ((c >> 5 & 31) * 2 / 8 + 4 * 6 / 8) << 5 |
           ((c & 31) * 2 / 8 + 7 * 6 / 8);
}

int
main(void)
{
    OvData data;
    const char *what;
    int i, n, x, y, sx = 100, sy = 100, frame = 0, bolts = 0;

    /* 13 colours, and the three of ov_solids. */
    for (i = 0; i < 8; i++)
        plut[i] = (u32)pick(32768) << 16 | (u32)pick(32768);
    for (i = 0; i < OV_SOLIDS; i++)
        plut[i + 3] = (plut[i + 3] & 0xFFFF0000UL) | ov_solids[i];
    for (i = 0; i < OV_W * OV_H; i++)
        bytes[i] = (unsigned char)value();
    data.density = data.traffic = data.pollution = data.crime = data.land =
        bytes;
    data.growth = data.fire = data.police = cells;
    ov_set(&overlay, OV_ALL, &data);
    for (i = 0; i < 960 * 8; i++)
        art[i] = (u32)pick(65536) << 16 | (u32)pick(65536);
    for (i = 0; i < 12000; i++)
        change(pick(MV_WORLD_X), pick(MV_WORLD_Y));
    anim_init();
    test_anim = anim;
    test_anim.smoke = smoke;
    if (zv_init(&test_anim, &what) < 0) {
        printf("zoomtest: %s\n", what);
        return 1;
    }
    for (n = 0; n < PICTURES; n++) {
        for (i = pick(30); i > 0; i--)
            change(pick(MV_WORLD_X), pick(MV_WORLD_Y));
        switch (pick(8)) {
        case 0:                      /* anywhere, the corners included */
            sx = pick(ZV_MAX_SX + 200) - 100;
            sy = pick(ZV_MAX_SY + 200) - 100;
            break;
        case 1:                      /* once round the kept picture */
            sx += (pick(3) - 1) * 41 * 8;
            sy += (pick(3) - 1) * 32 * 8;
            break;
        case 2:
        case 3:
            sx += pick(65) - 32;
            sy += pick(65) - 32;
            break;
        }
        sx = sx < ZV_MIN_SX ? ZV_MIN_SX : sx > ZV_MAX_SX ? ZV_MAX_SX : sx;
        if (pick(10) == 0) {
            bars_top = pick(2);
            bars_bottom = pick(2);
        }
        /* As main.c's, whether there are bars or not: 20 and 16 further. */
        sy = sy < ZV_MIN_SY - 20 ? ZV_MIN_SY - 20 :
             sy > ZV_MAX_SY + 16 ? ZV_MAX_SY + 16 : sy;
        if (pick(40) == 0)
            ov_set(&overlay, pick(OV_COUNT), &data);
        for (i = pick(30); i > 0; i--)
            bytes[pick(OV_W * OV_H)] = (unsigned char)value();
        cells[pick(15 * OV_CELL_H)] = (short)(value() * (pick(2) ? 1 : -1));
        if (pick(3) == 0)
            frame = (frame + 1) % ANIM_FRAMES;
        if (pick(4) == 0)
            bolts = !bolts;
        memset(screen, 0xff, sizeof screen);
        zv_draw(0, (const unsigned short *)swapped, &test_anim, frame, bolts,
                overlay.kind == OV_ALL ? NULL : &overlay, NULL, sx, sy);
        for (y = 0; y < MV_SCREEN_H; y++)
            for (x = 0; x < MV_SCREEN_W; x++)
            {
                int want = expected(sx + x, sy + y, frame, bolts);

                /* The bars' lines cover these, so either will do. */
                if ((bars_top && (y == 34 || y == 35)) ||
                    (bars_bottom && (y == 208 || y == 209)))
                    continue;
                if ((bars_top && y < 34) || (bars_bottom && y >= 210))
                    want = behind(want);
                if (screen[y][x] != want) {
                    printf("zoomtest: picture %d, view %d %d, frame %d, bolts "
                           "%d, overlay %d, bars %d %d: pixel %d %d is %d, not "
                           "%d\n", n, sx, sy, frame, bolts, overlay.kind,
                           bars_top, bars_bottom, x, y, screen[y][x], want);
                    return 1;
                }
            }
    }
    printf("zoomtest: %d pictures the same, of up to %d cels\n", PICTURES,
           most_cels);
    return 0;
}
