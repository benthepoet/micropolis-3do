/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 3DO map view.
 *
 * The 960 tiles are 4-bit coded cels sharing one 16-entry PLUT (the
 * tile art uses 14 colours)
 * (tools/m1/tiles4.py): tile n's pixels are the 128 bytes at n * 128 in
 * m1/tiles.4bpp. The view is a fixed list of 21 x 16 cels, enough to
 * cover the screen at any pixel offset. Each frame points every cel at
 * its tile's pixels and moves it to its place; cels past the map's edge
 * are skipped, and the screen is cleared to black first when the view
 * reaches past an edge (mapview.h, MV_MARGIN). The cel engine clips cels
 * that run off the screen.
 *
 * The CCB values are those 3it writes for a 16x16 coded 4-bit cel with
 * its preamble in the CCB (flags 0x47E64420, PRE0 0x3C3, PRE1 0x100F),
 * with absolute pointers. CCB_BGND is set, so index 0 (dirt) is drawn,
 * not transparent. CCB_NOBLK is also set: without it the cel engine
 * writes black as "near black" (red 1 of 31), because the display shows
 * a frame-buffer pixel of exactly 0 as its background colour. With it,
 * the tiles' black is written as 0 and shown as the background, black,
 * the colour the original draws. Found by the frame-buffer check
 * (tools/m1/fbcheck.sh, with tools/emu/oprun from PR #14); Opera models it
 * (opera_madam.c, RGB15_NEAR_BLACK).
 *
 * The tile number follows the original editor (g_bigmap.c:121-129),
 * with the lightning bolt that blinks on unpowered zones when mv_blink
 * says so, and without the editor's dynamic filter
 * (g_bigmap.c:131-136). That filter is on only after the editor's
 * DynamicFilter command sets it (w_editor.c:716-729); weditor.tcl starts
 * it at 0 (line 76). tools/m1/render.py draws the same view on the PC.
 *
 * An overlay (overlay.h) hides tiles and tints others. A tinted tile is drawn
 * with a palette that is already mixed: mixing with the screen is too slow on
 * the FZ-1 (docs/INTERFACE.md). Only the game has them (MV_OVERLAYS), so the
 * other discs with this view stay as they were. The same goes for the HUD's bars
 * (bars.h, MV_BARS), behind which the tiles have darker colours.
 */
#include "mapview.h"
#include "anim.h"
#ifdef MV_OVERLAYS
#include "overlay.h"
#endif
#include "bars.h"

#include "blockfile.h"
#include "graphics.h"
#include "mem.h"

#define LOMASK 1023
#define TILE_COUNT 960
#define PWRBIT 0x8000
#define ZONEBIT 0x0400
#define LIGHTNINGBOLT 827
#define TILE_BYTES 128
#define COLS 21
#define ROWS 16

#define TILE_FLAGS (CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | \
                    CCB_LDPRS | CCB_LDPPMP | CCB_LDPLUT | CCB_CCBPRE | \
                    CCB_YOXY | CCB_ACW | CCB_ACCW | CCB_ACE | CCB_USEAV | \
                    CCB_BGND | CCB_NOBLK)
#define TILE_PRE0 (PRE0_BPP_4 | ((16 - PRE0_VCNT_PREFETCH) << PRE0_VCNT_SHIFT))
#define TILE_PRE1 (PRE1_TLLSB_PDC0 | \
                   ((16 - PRE1_TLHPCNT_PREFETCH) << PRE1_TLHPCNT_SHIFT))

/* How far above the map the view can start: whole tiles. */
#ifdef MV_BARS
#define ABOVE 48
#else
#define ABOVE 16
#endif

static unsigned char *tiles;
static u16 *plut;
#ifdef MV_OVERLAYS
/* The palette, tinted, and the same behind a bar. The first isn't tinted. */
static u32 mixed[2][OV_TINTS][8];
static u32 solids[OV_SOLIDS][TILE_BYTES / 4];
static Overlay *overlay;
#endif
static CCB cels[COLS * ROWS];
static CCB *follow;
static const Anim *anim_now;
static int anim_frame;
static int bolts;

void mv_animate(const Anim *a, int frame)
{
    anim_now = a;
    anim_frame = frame & (ANIM_FRAMES - 1);
}

void mv_blink(int on)
{
    bolts = on;
}

void mv_follow(CCB *more)
{
    follow = more;
}

#ifdef MV_OVERLAYS
void mv_overlay(Overlay *o)
{
    int i;

    if (o == NULL && overlay != NULL)
        for (i = 0; i < COLS * ROWS; i++)
            cels[i].ccb_PLUTPtr = plut;
    overlay = o;
}

#endif

Err mv_init(const char **what)
{
    s32 size;
    int i;
#ifdef MV_OVERLAYS
    int j;
#endif

    *what = "m1/tiles.4bpp";
    tiles = (unsigned char *)LoadFile("m1/tiles.4bpp", &size, MEMTYPE_CEL);
    if (tiles == NULL || size != TILE_COUNT * TILE_BYTES)
        return -1;
    *what = "m1/tiles.plut";
    plut = (u16 *)LoadFile("m1/tiles.plut", &size, MEMTYPE_CEL);
    if (plut == NULL || size != 32)
        return -1;
#ifdef MV_OVERLAYS
    if (!ov_solid_tiles((u32 *)plut, solids[0], TILE_BYTES / 4))
        return -1;
    ov_palettes((u32 *)plut, mixed[0]);
    for (i = 0; i < OV_TINTS; i++)
        for (j = 0; j < 8; j++)
            mixed[1][i][j] = BARS_DARK(mixed[0][i][j]);
#endif
    *what = "";

    for (i = 0; i < COLS * ROWS; i++) {
        CCB *c = &cels[i];

        c->ccb_Flags = TILE_FLAGS;
        c->ccb_NextPtr = (i + 1 < COLS * ROWS) ? &cels[i + 1] : NULL;
        c->ccb_SourcePtr = (CelData *)tiles;
        c->ccb_PLUTPtr = plut;
        c->ccb_XPos = 0;
        c->ccb_YPos = 0;
        c->ccb_HDX = 1 << 20;
        c->ccb_HDY = 0;
        c->ccb_VDX = 0;
        c->ccb_VDY = 1 << 16;
        c->ccb_HDDX = 0;
        c->ccb_HDDY = 0;
        c->ccb_PIXC = 0x1F001F00;
        c->ccb_PRE0 = TILE_PRE0;
        c->ccb_PRE1 = TILE_PRE1;
        c->ccb_Width = 16;
        c->ccb_Height = 16;
    }
    cels[COLS * ROWS - 1].ccb_Flags |= CCB_LAST;
    return 0;
}

static void mv_black(Item bitmap, int x0, int y0, int x1, int y1)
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

#ifdef MV_BARS
#define PIECE_PRE0(rows) (PRE0_BPP_4 | \
                          (((rows) - PRE0_VCNT_PREFETCH) << PRE0_VCNT_SHIFT))
/* The second piece of each tile that a bar's edge crosses. */
static CCB halves[2][COLS];

/* Gives the tiles behind the bars their dark palettes. The first tile row is
 * oy pixels above the screen. mv_draw has just set every tile's picture and
 * place, and lay_over its palette if there is an overlay. The rest is put
 * right here, for each row that a bar can touch, with the bars gone too.
 * Returns the last cel of the map. */
static CCB *behind_bars(int oy)
{
    static int set;                  /* the last picture had bars */
    CCB *end = &cels[COLS * ROWS - 1];
    int r, c;

    if (!bars_top && !bars_bottom && !set)
        return end;
    set = bars_top || bars_bottom;
    for (c = 0; c < 2 * COLS; c++) {
        CCB *half = &halves[c / COLS][c % COLS];

        if (half->ccb_SourcePtr == NULL)
            *half = cels[0];
        half->ccb_Flags = TILE_FLAGS | CCB_SKIP;
        half->ccb_NextPtr = half + 1;    /* the last one's is set below */
    }
    for (r = 0; r < ROWS; r++) {
        CCB *cel = &cels[r * COLS], *half = halves[r >= ROWS / 2];
        int y = r * 16 - oy, dark, dark2 = 0, n = bars_cut(y, 16, &dark);

        /* Rows 48 to 191 are never behind one. */
        if (r >= 4 && r < ROWS - 3)
            continue;
        if (n < 16)
            bars_cut(y + n, 16 - n, &dark2);
        for (c = 0; c < COLS; c++, cel++, half++) {
            u32 *light = (u32 *)plut, *darker = mixed[1][0];

            /* Off the map, it is put back as it was at first. It can come
             * onto the map again when there are no bars. */
            if (cel->ccb_Flags & CCB_SKIP) {
                cel->ccb_PLUTPtr = plut;
                cel->ccb_PRE0 = TILE_PRE0;
                continue;
            }
            if (overlay != NULL) {
                light = (u32 *)cel->ccb_PLUTPtr;
                darker = light + OV_TINTS * 8;
            }
            cel->ccb_PLUTPtr = dark ? darker : light;
            cel->ccb_PRE0 = PIECE_PRE0(n);
            if (n == 16)
                continue;
            half->ccb_Flags = TILE_FLAGS;
            half->ccb_SourcePtr = (CelData *)(
                (unsigned char *)cel->ccb_SourcePtr + n * 8);
            half->ccb_XPos = cel->ccb_XPos;
            half->ccb_YPos = cel->ccb_YPos + (Coord)(n * 65536L);
            half->ccb_PLUTPtr = dark2 ? darker : light;
            half->ccb_PRE0 = PIECE_PRE0(16 - n);
        }
    }
    if (!set)
        return end;
    end->ccb_Flags &= ~CCB_LAST;
    end->ccb_NextPtr = halves[0];
    return &halves[1][COLS - 1];
}
#endif

#ifdef MV_OVERLAYS
/* Puts the overlay on the cels of a picture whose first tile is (tx0, ty0).
 * It is a pass of its own because one more test in mv_draw's loop cost 1.2 ms
 * a picture in Opera, without any overlay. */
static void lay_over(const unsigned short *map, int tx0, int ty0)
{
    Overlay *o = overlay;
    int r, c, t;

    ov_look(o, tx0, ty0, tx0 + COLS, ty0 + ROWS);
    for (c = 0; c < COLS; c++) {
        int mx = tx0 + c;
        const unsigned char *tints;
        CCB *cel = &cels[c];

        if ((unsigned)mx >= MV_WORLD_X)
            continue;
        tints = o->tints[mx / 2];
        for (r = 0; r < ROWS; r++, cel += COLS) {
            int my = ty0 + r;

            if ((unsigned)my >= MV_WORLD_Y)
                continue;
            cel->ccb_PLUTPtr = mixed[0][tints[my / 2]];
            if (o->filters &&
                (t = ov_tile(o, map[mx * MV_WORLD_Y + my])) >= 0)
                cel->ccb_SourcePtr = (CelData *)(
                    t >= OV_SOLID ? (unsigned char *)solids[t - OV_SOLID] :
                    tiles + t * TILE_BYTES);
        }
    }
}
#endif

void mv_draw(Item bitmap, const unsigned short *map, int sx, int sy)
{
    /* sx is at least -16, and sy -ABOVE, so these divide non-negative values. */
    int tx0 = (sx + 16) / 16 - 1;
    int ty0 = (sy + ABOVE) / 16 - ABOVE / 16;
    int ox = (sx + 16) % 16;
    int oy = (sy + ABOVE) % 16;
    const Anim *a = anim_now;
    int frame = anim_frame;
    /* No map value has these bits alone, so nothing matches it. */
    int dark = bolts ? ZONEBIT : -1;
    const unsigned short *now = a != NULL ? a->frames[frame] : NULL;
    CCB *cel = cels;
    long x, y;
    int r, c, mx, my, at;

    /* Past the map's edge no cel is drawn, so clear the strip there
       first: at most MV_MARGIN pixels on each side,
       or a little more at the top and bottom under the HUD's bars. Clearing the whole
       screen every frame cost enough to slow scrolling at the edges on
       the FZ-1 (owner, PR #13). Each strip reaches one pixel further in
       than it needs to, whichever way FillRect counts its right and
       bottom edges; the tiles drawn next cover that pixel. */
    if (sx < 0)
        mv_black(bitmap, 0, 0, -sx + 1, MV_SCREEN_H);
    if (sy < 0)
        mv_black(bitmap, 0, 0, MV_SCREEN_W, -sy + 1);
    if (sx > MV_WORLD_X * 16 - MV_SCREEN_W)
        mv_black(bitmap, MV_WORLD_X * 16 - sx - 1, 0, MV_SCREEN_W, MV_SCREEN_H);
    if (sy > MV_WORLD_Y * 16 - MV_SCREEN_H)
        mv_black(bitmap, 0, MV_WORLD_Y * 16 - sy - 1, MV_SCREEN_W, MV_SCREEN_H);

    /* Everything that steps evenly from tile to tile is added up, not
       multiplied out: this runs 336 times a picture. */
    y = -oy * 65536L;
    for (r = 0, my = ty0; r < ROWS; r++, my++, y += 16 * 65536L) {
        x = -ox * 65536L;
        at = tx0 * MV_WORLD_Y + my;
        for (c = 0, mx = tx0; c < COLS;
             c++, mx++, at += MV_WORLD_Y, x += 16 * 65536L, cel++) {
            int tile, t;

            if ((unsigned)mx >= MV_WORLD_X || (unsigned)my >= MV_WORLD_Y) {
                cel->ccb_Flags |= CCB_SKIP;
                continue;
            }
            if (cel->ccb_Flags & CCB_SKIP)
                cel->ccb_Flags &= ~CCB_SKIP;
            tile = map[at];
            if ((tile & (ZONEBIT | PWRBIT)) == dark)
                tile = LIGHTNINGBOLT;
            else if (a != NULL)
                tile = ANIM_SHOWN(a, now, map, tile, mx, my, frame);
            t = tile & LOMASK;
            if (t >= TILE_COUNT)
                t -= TILE_COUNT;
            cel->ccb_SourcePtr = (CelData *)(tiles + t * TILE_BYTES);
            cel->ccb_XPos = (Coord)x;
            cel->ccb_YPos = (Coord)y;
        }
    }
#ifdef MV_OVERLAYS
    if (overlay != NULL)
        lay_over(map, tx0, ty0);
#endif
#ifdef MV_BARS
    cel = behind_bars(oy);
#else
    cel = &cels[COLS * ROWS - 1];
#endif
    if (follow != NULL) {
        cel->ccb_Flags &= ~CCB_LAST;
        cel->ccb_NextPtr = follow;
    } else {
        cel->ccb_Flags |= CCB_LAST;
        cel->ccb_NextPtr = NULL;
    }
#ifdef MV_BARS
    if (sx < 0 || sy < 0 || sx > MV_WORLD_X * 16 - MV_SCREEN_W ||
        sy > MV_WORLD_Y * 16 - MV_SCREEN_H) {
        DrawCels(bitmap, bars_back(&cels[0]));
        return;
    }
#endif
    DrawCels(bitmap, &cels[0]);
}
