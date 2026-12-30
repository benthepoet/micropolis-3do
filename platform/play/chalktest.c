/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Checks platform/video/chalkview.c on the PC: random lines, seen from every
 * kind of place, in both views and with the HUD's bars or without. Each pixel
 * must be what working out every tile's lines gives. With more lines than
 * there is room for, some may be missing, but nothing else may be there. The
 * drawing calls are stand-ins (pcstub/). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../video/mapview.h"
#include "../video/chalkview.h"
#include "../video/bars.h"

#define PICTURES 6000

static unsigned char screen[MV_SCREEN_H][MV_SCREEN_W];
static unsigned char want[MV_SCREEN_H][MV_SCREEN_W];
static Chalk chalk;
static unsigned long state = 1;

static int
pick(int n)
{
    state = (state * 1103515245UL + 12345UL) & 0x7fffffffUL;
    return (int)((state >> 8) % (unsigned long)n);
}

void *
AllocMem(s32 size, u32 type)
{
    (void)type;
    return malloc((size_t)size);
}

static void
plot(unsigned char to[MV_SCREEN_H][MV_SCREEN_W], int x, int y, int v)
{
    if (x >= 0 && x < MV_SCREEN_W && y >= 0 && y < MV_SCREEN_H)
        to[y][x] = (unsigned char)v;
}

static int
is_dark(int y)
{
    return (bars_top && y < BARS_TOP) || (bars_bottom && y >= BARS_BOTTOM);
}

/* 1: white, 2: as it is behind a bar. */
static int
draw(const CCB *c)
{
    int n = 0, x, y;

    for (; c != NULL; c = c->ccb_Flags & CCB_LAST ? NULL : c->ccb_NextPtr) {
        int x0 = c->ccb_XPos >> 16, y0 = c->ccb_YPos >> 16;
        const u32 *from = (const u32 *)c->ccb_SourcePtr;
        int bits = (c->ccb_PRE0 & 7) == PRE0_BPP_1;
        int w = bits ? (int)(c->ccb_PRE1 & 0x7ff) + 1 : (int)(c->ccb_HDX >> 20);
        int h = bits ? (int)(c->ccb_PRE0 >> 6 & 0x3ff) + 1 :
                (int)(c->ccb_VDY >> 16);
        u32 colour = bits ? *(const u32 *)c->ccb_PLUTPtr & 0xffff :
                     from[0] >> 16;

        n++;
        for (y = 0; y < h; y++)
            for (x = 0; x < w; x++)
                if (!bits || (from[y * 2 + x / 32] >> (31 - x % 32) & 1))
                    plot(screen, x0 + x, y0 + y,
                         colour == MakeRGB15(30, 30, 30) ? 1 : 2);
    }
    return n;
}

static void
fill(int x, int y, int w, int h)
{
    int i, j;

    for (j = y; j < y + h; j++)
        for (i = x; i < x + w; i++)
            plot(want, i, j, is_dark(j) ? 2 : 1);
}

static void
expect(int sx, int sy, int tile)
{
    int x, y, i, thick = tile == 8 ? 2 : 3;

    memset(want, 0, sizeof want);
    for (x = 0; x < MV_WORLD_X; x++)
        for (y = 0; y < MV_WORLD_Y; y++) {
            int c = chalk.at[x * MV_WORLD_Y + y];
            /* The first pixel of a line's width. */
            int px = x * tile + tile / 2 - 1 - sx;
            int py = y * tile + tile / 2 - 1 - sy;

            if (c & CK_RIGHT)
                fill(px, py, tile + thick, thick);
            if (c & CK_DOWN)
                fill(px, py, thick, tile + thick);
            for (i = 0; i < tile + thick; i++) {
                /* An X server gives a row 5 pixels, 2 on each side of the
                   middle. Zoomed out they are 3. */
                if (c & CK_RIGHT_DOWN)
                    fill(px - (tile == 8 ? 1 : 2) + i, py + i,
                         tile == 8 ? 3 : 5, 1);
                if (c & CK_LEFT_DOWN)
                    fill(px - i, py + i, tile == 8 ? 3 : 5, 1);
            }
            if ((c & CK_DOT) && tile == 8) {
                fill(px - 1, py, 4, 2);
                fill(px, py - 1, 2, 4);
            } else if (c & CK_DOT) {
                /* From an X server: XFillArc, 6 by 6. */
                static const char *const rows[6] = {
                    "...#..", ".#####", ".#####", "######", ".#####", ".#####"
                };
                int j;

                for (j = 0; j < 6; j++)
                    for (i = 0; i < 6; i++)
                        if (rows[j][i] == '#')
                            fill(px - 2 + i, py - 2 + j, 1, 1);
            }
        }
}

/* Each step where the odds have it, but none off the map. */
static void
scatter(int odds)
{
    int x, y, kind;

    chalk_clear(&chalk);
    for (x = 0; x < MV_WORLD_X; x++)
        for (y = 0; y < MV_WORLD_Y; y++)
            for (kind = CK_RIGHT; kind <= CK_DOT; kind <<= 1)
                if (pick(1000) < odds &&
                    !(y == MV_WORLD_Y - 1 && (kind & (CK_RIGHT_DOWN | CK_DOWN |
                                                      CK_LEFT_DOWN))) &&
                    !(x == MV_WORLD_X - 1 && (kind & (CK_RIGHT |
                                                      CK_RIGHT_DOWN))) &&
                    !(x == 0 && kind == CK_LEFT_DOWN))
                    chalk.at[x * MV_WORLD_Y + y] |= kind;
    chalk_list(&chalk);
}

int
main(void)
{
    int i, x, y, most = 0, whole = 0, missing = 0;

    if (ck_init() != 0)
        return 1;
    for (i = 0; i < PICTURES; i++) {
        int tile = pick(2) ? 8 : 16, sx, sy, n, less = 0;

        if (i % 50 == 0)
            scatter(i % 1000 == 0 ? 1000 : i % 1000 == 500 ? 400 :
                    1 + pick(30));
        sx = pick(MV_WORLD_X * tile - MV_SCREEN_W + 64) - 32;
        sy = pick(MV_WORLD_Y * tile - MV_SCREEN_H + 96) - 48;
        bars_top = pick(2);
        bars_bottom = pick(2);
        memset(screen, 0, sizeof screen);
        n = draw(ck_cels(NULL, &chalk, sx, sy, tile));
        if (n > most)
            most = n;
        expect(sx, sy, tile);
        for (y = 0; y < MV_SCREEN_H; y++) {
            /* A bar's line covers these, so they can be either. */
            if ((bars_top && y >= BARS_TOP && y < BARS_TOP + BARS_LINE) ||
                (bars_bottom && y >= BARS_BOTTOM - BARS_LINE &&
                 y < BARS_BOTTOM))
                continue;
            for (x = 0; x < MV_SCREEN_W; x++)
                if (screen[y][x] == 0 && want[y][x] != 0)
                    less = 1;
                else if (screen[y][x] != want[y][x]) {
                    printf("chalktest: picture %d, %d %d: %d, not %d\n", i, x,
                           y, screen[y][x], want[y][x]);
                    return 1;
                }
        }
        if (less && n < 800 && chalk.nstrokes < CK_STROKES) {
            printf("chalktest: picture %d lacks lines with %d cels\n", i, n);
            return 1;
        }
        whole += !less;
        missing += less;
    }
    printf("chalktest: %d pictures the same, of up to %d cels, and %d with "
           "more lines than there is room for\n", whole, most, missing);
    return whole < PICTURES * 3 / 4 || missing == 0;
}
