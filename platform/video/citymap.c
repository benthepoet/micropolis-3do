/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 3DO city map.
 *
 * The tile rule is the original's (g_smmaps.c): the map's own tile numbers,
 * without bolts or sprites, and what the overlay makes of them. Its tiles are 2x2 averages of the
 * full-size ones (tools/m1/mini.py).
 *
 * The picture is 16-bit, in the frame buffer's form, where each word holds a
 * pixel and the one below it. So a tile is exactly two words.
 *
 * Everything is one list of cels. The plain parts are one pixel each,
 * stretched. FillRect isn't used: it drops the lowest bit of blue, and fills
 * a pixel more to the right and below than Rect seems to say (Opera).
 *
 * The map has to start on a word, as the core's does.
 */
#include "citymap.h"
#include "chalk.h"
#include "mapview.h"

#include "blockfile.h"
#include "graphics.h"
#include "mem.h"

#define LOMASK 1023
#define TILE_COUNT 960
#define PIC_X 16                     /* tools/ui/mockups.py, MAP_X */
#define PIC_Y 24
#define PIC_W (MV_WORLD_X * 2)
#define PIC_H (MV_WORLD_Y * 2)
#define EDGE_W 2
#define LEFT (PIC_X - EDGE_W)
#define TOP (PIC_Y - EDGE_W)
#define RIGHT (PIC_X + PIC_W + EDGE_W)
#define BOTTOM (PIC_Y + PIC_H + EDGE_W)
#define SIDE_X 264                   /* tools/ui/mapside.py */
#define SIDE_Y 20
#define SIDE_W 32
#define SIDE_H 204
#define SIDE_BYTES (SIDE_W * SIDE_H / 2)
#define TITLE_X 16
#define TITLE_Y 12
#define TITLE_W 160
#define TITLE_H 10
#define TITLE_BYTES (TITLE_W / 8 * TITLE_H)

/* mockups.py's PANEL, EDGE and YELLOW. */
#define PANEL MakeRGB15(3, 4, 7)
#define EDGE MakeRGB15(11, 13, 20)
#define YELLOW MakeRGB15(31, 27, 10)
#define WHITE MakeRGB15(30, 30, 30)

#define FLAGS (CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | \
               CCB_LDPRS | CCB_LDPPMP | CCB_CCBPRE | CCB_YOXY | CCB_ACW | \
               CCB_ACCW | CCB_ACE | CCB_BGND | CCB_NOBLK)

static const u32 *art;               /* 2 words a tile */
static u32 *picture;                 /* PIC_W words for two rows */
/* A pixel of each plain colour. A row of a cel is at least two words. */
static u32 panel[2] = { PANEL << 16, 0 };
static u32 edge[2] = { EDGE << 16, 0 };
static u32 yellow[2] = { YELLOW << 16, 0 };
static u32 title_colours[1] = { PANEL << 16 | YELLOW };
static unsigned char *sides, *titles;
static CCB panel_cel, side_cel, title_cel, edge_cels[4], pic_cel, box_cels[4];

/* mockups.py's MAP_KEYS: which of the pictures beside the map goes with each
 * kind of map. */
static const unsigned char keys[OV_COUNT] = {
    0, 0, 0, 0, 3, 0, 1, 2, 1, 1, 1, 1, 1, 1
};

static void place(CCB *c, void *source, int x, int y, int w, int h)
{
    c->ccb_SourcePtr = (CelData *)source;
    c->ccb_XPos = (Coord)(x * 65536L);
    c->ccb_YPos = (Coord)(y * 65536L);
    c->ccb_HDX = 1 << 20;
    c->ccb_VDY = 1 << 16;
    c->ccb_PIXC = 0x1F001F00;
    c->ccb_Width = w;
    c->ccb_Height = h;
}

static void plain(CCB *c, u32 *colour)
{
    place(c, colour, 0, 0, 1, 1);
    c->ccb_Flags = FLAGS;
    c->ccb_PRE0 = PRE0_LINEAR | PRE0_BPP_16;
    c->ccb_PRE1 = PRE1_TLLSB_PDC0;   /* two words a row, one pixel */
}

static void frame(CCB *c, int x0, int y0, int x1, int y1, int thick);

Err cm_init(const char **what)
{
    CCB *order[12];
    s32 size;
    int i;

    *what = "m1/tiles2.lr16";
    art = (const u32 *)LoadFile("m1/tiles2.lr16", &size, MEMTYPE_ANY);
    if (art == NULL || size != TILE_COUNT * 8)
        return -1;
    *what = "m1/mapside.4bpp";
    sides = (unsigned char *)LoadFile("m1/mapside.4bpp", &size, MEMTYPE_CEL);
    if (sides == NULL || size != 4 * SIDE_BYTES)
        return -1;
    *what = "m1/maptitle.1bpp";
    titles = (unsigned char *)LoadFile("m1/maptitle.1bpp", &size, MEMTYPE_CEL);
    if (titles == NULL || size != OV_COUNT * TITLE_BYTES)
        return -1;
    *what = "m1/mapside.plut";
    side_cel.ccb_PLUTPtr = LoadFile("m1/mapside.plut", &size, MEMTYPE_CEL);
    if (side_cel.ccb_PLUTPtr == NULL || size != 32)
        return -1;
    *what = "memory for the city map";
    picture = (u32 *)AllocMem((s32)PIC_W * PIC_H * 2, MEMTYPE_VRAM);
    if (picture == NULL)
        return -1;
    *what = "";

    place(&pic_cel, picture, PIC_X, PIC_Y, PIC_W, PIC_H);
    pic_cel.ccb_Flags = FLAGS;
    pic_cel.ccb_PRE0 = PRE0_LINEAR | PRE0_BPP_16 |
                       ((PIC_H / 2 - PRE0_VCNT_PREFETCH) << PRE0_VCNT_SHIFT);
    pic_cel.ccb_PRE1 = PRE1_LRFORM | PRE1_TLLSB_PDC0 |
                       ((PIC_W - PRE1_WOFFSET_PREFETCH) <<
                        PRE1_WOFFSET10_SHIFT) |
                       ((PIC_W - PRE1_TLHPCNT_PREFETCH) << PRE1_TLHPCNT_SHIFT);

    place(&side_cel, sides, SIDE_X, SIDE_Y, SIDE_W, SIDE_H);
    side_cel.ccb_Flags = FLAGS | CCB_LDPLUT;
    side_cel.ccb_PRE0 = PRE0_BPP_4 |
                        ((SIDE_H - PRE0_VCNT_PREFETCH) << PRE0_VCNT_SHIFT);
    side_cel.ccb_PRE1 = PRE1_TLLSB_PDC0 |
                        ((SIDE_W / 8 - PRE1_WOFFSET_PREFETCH) <<
                         PRE1_WOFFSET8_SHIFT) |
                        ((SIDE_W - PRE1_TLHPCNT_PREFETCH) <<
                         PRE1_TLHPCNT_SHIFT);

    place(&title_cel, titles, TITLE_X, TITLE_Y, TITLE_W, TITLE_H);
    title_cel.ccb_Flags = FLAGS | CCB_LDPLUT;
    title_cel.ccb_PLUTPtr = title_colours;
    title_cel.ccb_PRE0 = PRE0_BPP_1 |
                         ((TITLE_H - PRE0_VCNT_PREFETCH) << PRE0_VCNT_SHIFT);
    title_cel.ccb_PRE1 = PRE1_TLLSB_PDC0 |
                         ((TITLE_W / 32 - PRE1_WOFFSET_PREFETCH) <<
                          PRE1_WOFFSET8_SHIFT) |
                         ((TITLE_W - PRE1_TLHPCNT_PREFETCH) <<
                          PRE1_TLHPCNT_SHIFT);

    plain(&panel_cel, panel);
    panel_cel.ccb_HDX = (s32)MV_SCREEN_W << 20;
    panel_cel.ccb_VDY = (s32)MV_SCREEN_H << 16;
    order[0] = &panel_cel;
    order[1] = &side_cel;
    order[2] = &title_cel;
    order[7] = &pic_cel;
    for (i = 0; i < 4; i++) {
        plain(&edge_cels[i], edge);
        plain(&box_cels[i], yellow);
        order[3 + i] = &edge_cels[i];
        order[8 + i] = &box_cels[i];
    }
    frame(edge_cels, LEFT, TOP, RIGHT, BOTTOM, EDGE_W);
    for (i = 0; i < 11; i++)
        order[i]->ccb_NextPtr = order[i + 1];
    order[11]->ccb_Flags |= CCB_LAST;
    return 0;
}

/* A tile at to: map value v, with an area's colour c over it (two of it, or
 * 0). */
#define TILE(to, v, c) do { \
    int t = (int)(v) & LOMASK, to_show; \
    u32 left, right; \
    if (o->filters && (to_show = ov_tile(o, (int)(v))) >= 0) \
        t = to_show; \
    else if (t >= TILE_COUNT) \
        t -= TILE_COUNT; \
    if (t >= OV_SOLID) \
        left = right = OV_PAIR(ov_solids[t - OV_SOLID]); \
    else { \
        left = art[t * 2]; \
        right = art[t * 2 + 1]; \
    } \
    if (c) { \
        left = OV_MIX(left, c); \
        right = OV_MIX(right, c); \
    } \
    (to)[0] = left; \
    (to)[1] = right; \
} while (0)

void cm_read(const unsigned short *map, Overlay *o)
{
    int x, y;

    side_cel.ccb_SourcePtr = (CelData *)(sides + keys[o->kind] * SIDE_BYTES);
    title_cel.ccb_SourcePtr = (CelData *)(titles + o->kind * TITLE_BYTES);
    ov_look(o, 0, 0, MV_WORLD_X, MV_WORLD_Y);
    for (x = 0; x < MV_WORLD_X; x++) {
        /* A word, two tiles, at a time: this ARM has no 16-bit load. An area
           is two tiles high as well. */
        const u32 *from = (const u32 *)(map + x * MV_WORLD_Y);
        const unsigned char *tints = o->tints[x / 2];
        u32 *to = picture + x * 2;

        for (y = 0; y < MV_WORLD_Y; y += 2) {
            u32 w = *from++, c = *tints++;

            if (c)
                c = OV_PAIR(ov_colours[c]);
            TILE(to, w >> 16, c);
            to += PIC_W;
            TILE(to, w & 0xFFFF, c);
            to += PIC_W;
        }
    }
}

/* Makes a pixel of the picture white. A word has two, the upper one first. */
static void dot(int x, int y)
{
    u32 *to = picture + y / 2 * PIC_W + x;

    if (y & 1)
        *to = (*to & 0xFFFF0000UL) | WHITE;
    else
        *to = (*to & 0xFFFF) | (u32)WHITE << 16;
}

void cm_chalk(const unsigned char *chalk)
{
    int x, y;

    /* A line of one pixel, as the original's (w_map.c, DrawMapInk), through
       the first pixel of each tile. */
    for (x = 0; x < MV_WORLD_X; x++)
        for (y = 0; y < MV_WORLD_Y; y++) {
            int c = *chalk++, px = x * 2, py = y * 2;

            /* The original forgets to make a dot's place smaller (BUG-028,
               DrawMapInk): 3 pixels a tile there, 2 here. */
            if (c & CK_DOT) {
                int far_x = (x * 16 + 7) * 2 / 3;
                int far_y = (y * 16 + (y == 0 ? 10 : 7)) * 2 / 3;

                if (far_x < PIC_W && far_y < PIC_H)
                    dot(far_x, far_y);
            }
            if (!(c & ~CK_DOT))
                continue;
            dot(px, py);
            if (c & CK_RIGHT) {
                dot(px + 1, py);
                dot(px + 2, py);
            }
            if (c & CK_RIGHT_DOWN) {
                dot(px + 1, py + 1);
                dot(px + 2, py + 2);
            }
            if (c & CK_DOWN) {
                dot(px, py + 1);
                dot(px, py + 2);
            }
            if (c & CK_LEFT_DOWN) {
                dot(px - 1, py + 1);
                dot(px - 2, py + 2);
            }
        }
}

/* Puts a plain cel at (x0, y0), up to but not including (x1, y1). */
static void stretch(CCB *c, int x0, int y0, int x1, int y1)
{
    c->ccb_XPos = (Coord)(x0 * 65536L);
    c->ccb_YPos = (Coord)(y0 * 65536L);
    c->ccb_HDX = (s32)(x1 - x0) << 20;
    c->ccb_VDY = (s32)(y1 - y0) << 16;
}

static void frame(CCB *c, int x0, int y0, int x1, int y1, int thick)
{
    stretch(&c[0], x0, y0, x1, y0 + thick);
    stretch(&c[1], x0, y1 - thick, x1, y1);
    stretch(&c[2], x0, y0, x0 + thick, y1);
    stretch(&c[3], x1 - thick, y0, x1, y1);
}

void cm_draw(Item bitmap, int whole, int x, int y, int w, int h)
{
    int x0 = PIC_X + x - 1, y0 = PIC_Y + y - 1;
    int x1 = PIC_X + x + w + 1, y1 = PIC_Y + y + h + 1;

    /* The edge is drawn each time: the box can cover it, but reaches no
       further. */
    frame(box_cels, x0 < LEFT ? LEFT : x0, y0 < TOP ? TOP : y0,
          x1 > RIGHT ? RIGHT : x1, y1 > BOTTOM ? BOTTOM : y1, 1);
    DrawCels(bitmap, whole ? &panel_cel : &edge_cels[0]);
}
