/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Checks platform/video/zoomview.c on the PC. It keeps tiles from one picture
 * to the next, so what it draws could be out of date. Here random maps
 * change, scroll, animate and blink, and every pixel of every picture must be
 * the one that looking up each tile afresh gives.
 *
 * The drawing calls are stand-ins (pcstub/). Tiles are random patterns, so a
 * wrong tile shows. zoomview.c reads the map two tiles to a word, the first
 * in the high half as on the 3DO, so its map here has each pair swapped. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../video/zoomview.h"
#include "../video/anim.h"
#include "../../core/animtab.h"

#define PICTURES 6000
#define BLACK 16
#define CELLS (MV_WORLD_X * MV_WORLD_Y)

static unsigned short city[CELLS];   /* the map, in order */
static u32 swapped[CELLS / 2];       /* what zoomview.c gets */
static u32 art[960 * 8];
static u16 plut[16];
static unsigned char screen[MV_SCREEN_H][MV_SCREEN_W];
static Anim test_anim;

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
        screen[y][x] = (unsigned char)v;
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
    (void)bitmap;
    for (;; c = c->ccb_NextPtr) {
        int stride = (int)(c->ccb_PRE1 >> 24) + 2;
        int w = (int)(c->ccb_PRE1 & 0x7ff) + 1;
        int h = (int)(c->ccb_PRE0 >> 6 & 0x3ff) + 1;
        const u32 *row = (const u32 *)c->ccb_SourcePtr;
        int x, y;

        for (y = 0; y < h; y++, row += stride)
            for (x = 0; x < w; x++)
                plot(c->ccb_XPos / 65536 + x, c->ccb_YPos / 65536 + y,
                     (int)(row[x / 8] >> (28 - x % 8 * 4) & 15));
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

static int
expected(int x, int y, int frame, int bolts)
{
    int tx = x / 8, ty = y / 8, v, t;

    if (x < 0 || y < 0 || tx >= MV_WORLD_X || ty >= MV_WORLD_Y)
        return BLACK;
    v = city[tx * MV_WORLD_Y + ty];
    if (bolts && (v & 0x400) && !(v & 0x8000))
        t = 827;
    else
        t = ANIM_SHOWN(&anim, anim.frames[frame], city, v, tx, ty, frame) &
            1023;
    return (int)(art[t * 8 + y % 8] >> (28 - x % 8 * 4) & 15);
}

int
main(void)
{
    const char *what;
    int i, n, x, y, sx = 100, sy = 100, frame = 0, bolts = 0;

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
        sy = sy < ZV_MIN_SY ? ZV_MIN_SY : sy > ZV_MAX_SY ? ZV_MAX_SY : sy;
        if (pick(3) == 0)
            frame = (frame + 1) % ANIM_FRAMES;
        if (pick(4) == 0)
            bolts = !bolts;
        memset(screen, 99, sizeof screen);
        zv_draw(0, (const unsigned short *)swapped, &test_anim, frame, bolts,
                NULL, sx, sy);
        for (y = 0; y < MV_SCREEN_H; y++)
            for (x = 0; x < MV_SCREEN_W; x++)
                if (screen[y][x] != expected(sx + x, sy + y, frame, bolts)) {
                    printf("zoomtest: picture %d, view %d %d, frame %d, bolts "
                           "%d: pixel %d %d is %d, not %d\n", n, sx, sy, frame,
                           bolts, x, y, screen[y][x],
                           expected(sx + x, sy + y, frame, bolts));
                    return 1;
                }
    }
    printf("zoomtest: %d pictures the same\n", PICTURES);
    return 0;
}
