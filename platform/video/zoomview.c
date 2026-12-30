/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 3DO zoomed-out map view.
 *
 * A cel for each tile, as mapview.c has, would be 1,271 cels a picture.
 * Instead the tiles in view are kept as one picture in memory, 41 by 32
 * tiles of 8x8 pixels, 4 bits each. A tile's row is one 32-bit word there,
 * so putting a tile in takes 8 loads and 8 stores, and only the tiles that
 * changed since the last picture are put in.
 *
 * The picture wraps: map tile (x, y) is always at column x % 41, row y % 32.
 * So when the view scrolls, the tiles that stay in it stay where they are.
 * The screen then needs up to 4 cels, one for each part the wrap cuts it
 * into.
 *
 * An overlay (overlay.h) changes which tiles are in the picture, and tints
 * areas of it. Each run of areas of one tint is then a cel of its own, with a
 * palette that is already mixed: mixing with the screen is too slow on the
 * FZ-1 (docs/INTERFACE.md).
 *
 * The map has to start on a word, as the core's does.
 *
 * The tiles are the original's at half their size (tools/m1/small.py), with
 * the palette of the full-size ones. The rule for which tile to show is
 * mapview.c's, and so are the cel's flags.
 */
#include "zoomview.h"
#include "anim.h"
#include "overlay.h"
#include "bars.h"

#include "blockfile.h"
#include "graphics.h"
#include "mem.h"

#define LOMASK 1023
#define TILE_COUNT 960
#define PWRBIT 0x8000
#define ZONEBIT 0x0400
#define LIGHTNINGBOLT 827
#define NEVER -1
#define COLS (MV_SCREEN_W / 8 + 1)
#define ROWS (MV_SCREEN_H / 8 + 2)   /* even, for the pairs */
#define ROW_WORDS (8 * COLS)         /* one row of tiles */

#define PART_FLAGS (CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | \
                    CCB_LDPRS | CCB_LDPPMP | CCB_CCBPRE | CCB_YOXY | \
                    CCB_ACW | CCB_ACCW | CCB_ACE | CCB_USEAV | \
                    CCB_BGND | CCB_NOBLK)

static const u32 *tiles;             /* 8 words each */
static u32 *plut;                    /* 16 colours */
/* It, tinted, and the same behind one of the HUD's bars (bars.h). The first
 * isn't tinted. */
static u32 mixed[2][OV_TINTS][8];
static u32 solids[OV_SOLIDS][8];
static u32 *picture;                 /* ROWS * ROW_WORDS */
/* What is at each place in it, for two tiles, one above the other. */
typedef struct Pair {
    u32 map;                         /* their map values */
    int when;                        /* see shown() */
    int tile[2];                     /* the tiles they show */
} Pair;
static Pair pairs[COLS][ROWS / 2];
/* Up to 12 without tints. With them: 41 by 31 tiles are up to 21 by 16 areas,
 * the wrap can cut a run of each row in two, and each bar's edge a row. */
#define PARTS (22 * 18)
static CCB parts[PARTS];
static int nparts;
static const u32 *loaded;            /* the last part's palette */
static int overlaid;                 /* the kind of overlay in the picture */

/* What each tile number needs. Most tiles of a built-up city have the map's
 * animation bit, but few of them have more than one picture. */
#define STILL 0
#define MOVES 1                      /* if it has the animation bit */
#define FIRE 2                       /* the same, and its place matters */
#define ODD 3                        /* shown() decides */
static unsigned char kinds[LOMASK + 1];

Err zv_init(const Anim *a, const char **what)
{
    s32 size;
    int i, j;

    *what = "m1/tiles8.4bpp";
    tiles = (const u32 *)LoadFile("m1/tiles8.4bpp", &size, MEMTYPE_ANY);
    if (tiles == NULL || size != TILE_COUNT * 32)
        return -1;
    *what = "m1/tiles.plut";
    plut = (u32 *)LoadFile("m1/tiles.plut", &size, MEMTYPE_CEL);
    if (plut == NULL || size != 32 || !ov_solid_tiles(plut, solids[0], 8))
        return -1;
    ov_palettes(plut, mixed[0]);
    for (i = 0; i < OV_TINTS; i++)
        for (j = 0; j < 8; j++)
            mixed[1][i][j] = BARS_DARK(mixed[0][i][j]);
    *what = "memory for the zoomed-out view";
    picture = (u32 *)AllocMem((s32)ROWS * ROW_WORDS * 4, MEMTYPE_CEL);
    if (picture == NULL)
        return -1;
    *what = "";
    for (i = 0; i <= LOMASK; i++) {
        kinds[i] = STILL;
        for (j = 0; j < ANIM_FRAMES; j++)
            if (a->frames[j][i] != i)
                kinds[i] = MOVES;
        if (ANIM_IS_FIRE(i))
            kinds[i] = FIRE;
        if (a->chimney[i] || i >= TILE_COUNT)
            kinds[i] = ODD;
    }
    for (i = 0; i < COLS; i++)
        for (j = 0; j < ROWS; j++)
            pairs[i][j / 2].tile[j % 2] = pairs[i][j / 2].when = NEVER;
    for (i = 0; i < PARTS; i++) {
        CCB *c = &parts[i];

        c->ccb_HDX = 1 << 20;
        c->ccb_HDY = 0;
        c->ccb_VDX = 0;
        c->ccb_VDY = 1 << 16;
        c->ccb_HDDX = 0;
        c->ccb_HDDY = 0;
        c->ccb_PIXC = 0x1F001F00;
    }
    return 0;
}

static void zv_black(Item bitmap, int x0, int y0, int x1, int y1)
{
    GrafCon gc;
    Rect rect;

    rect.rect_XLeft = x0;
    rect.rect_YTop = y0;
    rect.rect_XRight = x1;
    rect.rect_YBottom = y1;
    SetFGPen(&gc, MakeRGB15(0, 0, 0));
    FillRect(bitmap, &gc, &rect);
}

/* What map value v at (x, y) shows. *when gets 0 if v alone decides that,
 * now if the time does too (the animation's frame, the bolts' blinking), and
 * NEVER if more does: the place or the tiles around it. */
static int shown(const unsigned short *map, const Anim *a, int frame,
                 int bolts, int now, int v, int x, int y, int *when)
{
    int t = v & LOMASK;

    *when = 0;
    if ((v & (ZONEBIT | PWRBIT)) == ZONEBIT) {
        *when = now;
        if (bolts)
            return LIGHTNINGBOLT;
    }
    if (a->chimney[t] || ANIM_IS_FIRE(v))
        *when = NEVER;
    else if (v & 0x800)
        *when = now;
    t = ANIM_SHOWN(a, a->frames[frame], map, v, x, y, frame) & LOMASK;
    return t >= TILE_COUNT ? t - TILE_COUNT : t;
}

/* PLACE puts tile n into the picture at to. SHOWN is shown(), with the
 * commonest kinds of tile, and fire, done here: this runs up to 1,300 times a
 * picture. The overlay comes first. */
#define PLACE(to, n) do { \
    const u32 *s = (n) < OV_SOLID ? tiles + (n) * 8 : solids[(n) - OV_SOLID]; \
    (to)[0] = s[0]; \
    (to)[COLS] = s[1]; \
    (to)[2 * COLS] = s[2]; \
    (to)[3 * COLS] = s[3]; \
    (to)[4 * COLS] = s[4]; \
    (to)[5 * COLS] = s[5]; \
    (to)[6 * COLS] = s[6]; \
    (to)[7 * COLS] = s[7]; \
} while (0)
#define SHOWN(t, when, v, y) do { \
    if (o != NULL && (t = ov_tile(o, (int)(v))) >= 0) { \
        when = 0; \
        break; \
    } \
    t = (v) & LOMASK; \
    if (kinds[t] == ODD || ((v) & (ZONEBIT | PWRBIT)) == ZONEBIT) \
        t = shown(map, a, frame, bolts, now, (int)(v), x, y, &when); \
    else if (kinds[t] == STILL || !((v) & 0x800)) \
        when = 0; \
    else if (kinds[t] == MOVES) { \
        t = table[t]; \
        when = now; \
    } else { \
        t = a->frames[(frame + x * 5 + (y) * 3) & (ANIM_FRAMES - 1)][t]; \
        when = NEVER; \
    } \
} while (0)

/* Puts the map's tiles x0 to x1 - 1, y0 to y1 - 1 into the picture.
 *
 * The map is read a word, two tiles, at a time: this ARM has no 16-bit load.
 * A pair that has the same map values as the last time, and that nothing
 * else can have changed since, costs two compares. Most are like that. */
static void update(const unsigned short *map, const Anim *a, int frame,
                   int bolts, const Overlay *o, int x0, int y0, int x1,
                   int y1)
{
    const unsigned short *table = a->frames[frame];
    int now = 1 + frame * 2 + (bolts != 0);
    unsigned first = (unsigned)y0 / 2, last = (unsigned)(y1 + 1) / 2, y;
    int px = x0 % COLS, x;       /* first, last and y count pairs */

    for (x = x0; x < x1; x++) {
        const u32 *from = (const u32 *)(map + x * MV_WORLD_Y) + first;
        Pair *column = pairs[px];

        for (y = first; y < last; y++) {
            u32 w = *from++;
            Pair *p = &column[y % (ROWS / 2)];
            int t, when, when2;
            u32 *to;

            if (p->map == w && (p->when == 0 || p->when == now))
                continue;
            p->map = w;
            to = picture + y % (ROWS / 2) * 2 * ROW_WORDS + px;
            SHOWN(t, when, w >> 16, (int)y * 2);
            if (p->tile[0] != t) {
                p->tile[0] = t;
                PLACE(to, t);
            }
            w &= 0xffff;
            SHOWN(t, when2, w, (int)y * 2 + 1);
            if (p->tile[1] != t) {
                p->tile[1] = t;
                PLACE(to + ROW_WORDS, t);
            }
            p->when = when == NEVER || when2 == NEVER ? NEVER : when | when2;
        }
        if (++px == COLS)
            px = 0;
    }
}

/* A part of the picture: nx tiles by h pixel rows, from tile px of pixel row
 * py, to (x, y) on the screen. In pieces, if a bar's edge crosses it. The first
 * of a palette loads it for the next (docs/DRAWING.md). */
static void part(int px, int py, int nx, int h, int x, int y, int tint)
{
    int rows, dark;

    for (; h > 0; h -= rows, py += rows, y += rows) {
        CCB *c = &parts[nparts++];
        const u32 *colours;

        rows = bars_cut(y, h, &dark);
        colours = mixed[dark][tint];
        c->ccb_Flags = PART_FLAGS | (colours != loaded ? CCB_LDPLUT : 0);
        c->ccb_PLUTPtr = (void *)colours;
        loaded = colours;
        c->ccb_SourcePtr = (CelData *)(picture + py * COLS + px);
        c->ccb_XPos = (Coord)(x * 65536L);
        c->ccb_YPos = (Coord)(y * 65536L);
        c->ccb_PRE0 = PRE0_BPP_4 |
                      ((rows - PRE0_VCNT_PREFETCH) << PRE0_VCNT_SHIFT);
        c->ccb_PRE1 = PRE1_TLLSB_PDC0 |
                      ((COLS - PRE1_WOFFSET_PREFETCH) << PRE1_WOFFSET8_SHIFT) |
                      ((nx * 8 - PRE1_TLHPCNT_PREFETCH) << PRE1_TLHPCNT_SHIFT);
        c->ccb_Width = nx * 8;
        c->ccb_Height = rows;
        if (nparts > 1)
            c[-1].ccb_NextPtr = c;
    }
}

void zv_draw(Item bitmap, const unsigned short *map, const Anim *a,
             int frame, int bolts, Overlay *o, CCB *more, int sx, int sy)
{
    /* The tiles in view that are on the map. */
    int x0 = sx < 0 ? 0 : sx / 8, y0 = sy < 0 ? 0 : sy / 8;
    int x1 = (sx + MV_SCREEN_W + 7) / 8, y1 = (sy + MV_SCREEN_H + 7) / 8;
    int x, y, nx, ny;
    CCB *first = parts, *end;

    if (x1 > MV_WORLD_X)
        x1 = MV_WORLD_X;
    if (y1 > MV_WORLD_Y)
        y1 = MV_WORLD_Y;

    /* As mv_draw: only the strips past the map's edges, each a pixel
       further in than it needs. */
    if (sx < 0)
        zv_black(bitmap, 0, 0, -sx + 1, MV_SCREEN_H);
    if (sy < 0)
        zv_black(bitmap, 0, 0, MV_SCREEN_W, -sy + 1);
    if (sx > MV_WORLD_X * 8 - MV_SCREEN_W)
        zv_black(bitmap, MV_WORLD_X * 8 - sx - 1, 0, MV_SCREEN_W, MV_SCREEN_H);
    if (sy > MV_WORLD_Y * 8 - MV_SCREEN_H)
        zv_black(bitmap, 0, MV_WORLD_Y * 8 - sy - 1, MV_SCREEN_W, MV_SCREEN_H);

    /* Another overlay can change any tile. */
    if ((o != NULL ? o->kind : OV_ALL) != overlaid) {
        overlaid = o != NULL ? o->kind : OV_ALL;
        for (x = 0; x < COLS; x++)
            for (y = 0; y < ROWS / 2; y++)
                pairs[x][y].when = NEVER;
    }
    update(map, a, frame & (ANIM_FRAMES - 1), bolts,
           o != NULL && o->filters ? o : NULL, x0, y0, x1, y1);

    nparts = 0;
    loaded = NULL;
    if (o == NULL || !o->colours) {
        for (y = y0; y < y1; y += ny) {
            ny = ROWS - y % ROWS;
            if (ny > y1 - y)
                ny = y1 - y;
            for (x = x0; x < x1; x += nx) {
                nx = COLS - x % COLS;
                if (nx > x1 - x)
                    nx = x1 - x;
                part(x % COLS, y % ROWS * 8, nx, ny * 8, x * 8 - sx,
                     y * 8 - sy, 0);
            }
        }
    } else {
        /* A cel for each run of areas of one tint. A run ends where the
           picture wraps, too. */
        ov_look(o, x0, y0, x1, y1);
        for (y = y0; y < y1; y += ny) {
            int px = x0 % COLS;

            ny = (y & 1) || y + 1 == y1 ? 1 : 2;
            for (x = x0; x < x1; x += nx) {
                int tint = o->tints[x / 2][y / 2];
                int most = COLS - px < x1 - x ? COLS - px : x1 - x;

                nx = 2 - (x & 1);
                while (nx < most && o->tints[(x + nx) / 2][y / 2] == tint)
                    nx += 2;
                if (nx > most)
                    nx = most;
                part(px, y % ROWS * 8, nx, ny * 8, x * 8 - sx, y * 8 - sy,
                     tint);
                px += nx;
                if (px == COLS)
                    px = 0;
            }
        }
    }
    end = &parts[nparts - 1];
    end->ccb_NextPtr = more;
    if (more == NULL)
        end->ccb_Flags |= CCB_LAST;
#ifdef MV_BARS
    if (sx < 0 || sy < 0 || sx > MV_WORLD_X * 8 - MV_SCREEN_W ||
        sy > MV_WORLD_Y * 8 - MV_SCREEN_H)
        first = bars_back(first);
#endif
    DrawCels(bitmap, first);
}
