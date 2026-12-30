/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 3DO sprites.
 *
 * Each frame of each sprite type is a 4-bit coded cel, 32 or 48 pixels
 * square, all sharing one 16-entry PLUT (tools/m1/sprites4.py). Entry 0 is
 * see-through: CCB_BGND is off, so the cel engine leaves those pixels. The
 * other flags are the map tiles' (mapview.c). The first cel loads the PLUT
 * and the others reuse it (docs/DRAWING.md, section 3).
 *
 * A sprite is placed as the original's DrawSprite does (w_sprite.c): its
 * x and y plus its x_offset and y_offset, which city.c has already added,
 * less the view's corner. Sprites wholly off the screen get no cel; the
 * cel engine clips the rest.
 *
 * The zoomed-out view has its own pictures, half the size
 * (tools/m1/small.py), in the same order, so each starts at a quarter of
 * the place. A sprite at an odd pixel goes up or left by half of one.
 *
 * What is behind one of the HUD's bars has a darker palette, and a sprite that
 * a bar's edge crosses is two cels (bars.h). Only the game has bars (MV_BARS).
 */
#include "spriteview.h"
#include "sprites.h"
#include "bars.h"

#include "blockfile.h"
#include "mem.h"

#define SV_FLAGS (CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | \
                  CCB_LDPRS | CCB_LDPPMP | CCB_CCBPRE | CCB_YOXY | \
                  CCB_ACW | CCB_ACCW | CCB_ACE | CCB_USEAV | CCB_NOBLK)

static unsigned char *pictures, *small;
static u16 *plut;
static u32 dark_plut[8];
static CCB cels[2 * SV_MAX];

Err sv_init(const char **what)
{
    s32 size;
    int i;

    *what = "m1/sprites.4bpp";
    pictures = (unsigned char *)LoadFile("m1/sprites.4bpp", &size,
                                         MEMTYPE_CEL);
    if (pictures == NULL || size != SPRITE_BYTES)
        return -1;
    *what = "m1/sprites.plut";
    plut = (u16 *)LoadFile("m1/sprites.plut", &size, MEMTYPE_CEL);
    if (plut == NULL || size != 32)
        return -1;
    *what = "";
    for (i = 0; i < 8; i++)
        dark_plut[i] = BARS_DARK(((u32 *)plut)[i]);
    dark_plut[0] &= 0xFFFF;          /* the first is see-through */
    for (i = 0; i < 2 * SV_MAX; i++) {
        CCB *c = &cels[i];

        c->ccb_Flags = SV_FLAGS;
        c->ccb_NextPtr = NULL;
        c->ccb_SourcePtr = (CelData *)pictures;
        c->ccb_PLUTPtr = plut;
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

Err sv_init_small(const char **what)
{
    s32 size;

    *what = "m1/sprites8.4bpp";
    small = (unsigned char *)LoadFile("m1/sprites8.4bpp", &size, MEMTYPE_CEL);
    if (small == NULL || size != SPRITE_BYTES / 4)
        return -1;
    *what = "";
    return 0;
}

/* Rounded down. Sprites can be past the map's top and left edges. */
static int half(int v)
{
    return v >= 0 ? v / 2 : -((1 - v) / 2);
}

/* zoom is 0, or 1 for half the size. */
static CCB *make_cels(const SvSprite *list, int n, int sx, int sy, int zoom)
{
    CCB *first = NULL, *last = NULL;
    int i, used = 0, had = -1;       /* had: the last cel's palette */

    for (i = 0; i < n && used < 2 * SV_MAX - 1; i++) {
        const SvSprite *s = &list[i];
        const unsigned char *from;
        int size, x, y, at, rows, dark;
        CCB *c;

        if (s->type < 1 || s->type > 8 || s->frame < 1 ||
            s->frame > sprite_count[s->type])
            continue;
        size = sprite_size[s->type] >> zoom;
        x = (zoom ? half(s->x) : s->x) - sx;
        y = (zoom ? half(s->y) : s->y) - sy;
        if (x <= -size || y <= -size || x >= 320 || y >= 240)
            continue;
        from = zoom ? small + sprite_start[s->type][s->frame] / 4 :
               pictures + sprite_start[s->type][s->frame];
        /* At most two pieces: the bars are further apart than a sprite. */
        for (at = 0; at < size; at += rows) {
            rows = bars_cut(y + at, size - at, &dark);
            c = &cels[used++];
            c->ccb_Flags = SV_FLAGS | (dark != had ? CCB_LDPLUT : 0);
            had = dark;
            c->ccb_PLUTPtr = dark ? (void *)dark_plut : (void *)plut;
            c->ccb_SourcePtr = (CelData *)(from + at * size / 2);
            c->ccb_XPos = (Coord)(x * 65536L);
            c->ccb_YPos = (Coord)((y + at) * 65536L);
            c->ccb_PRE0 = PRE0_BPP_4 |
                          ((rows - PRE0_VCNT_PREFETCH) << PRE0_VCNT_SHIFT);
            c->ccb_PRE1 = PRE1_TLLSB_PDC0 |
                          ((size / 8 - PRE1_WOFFSET_PREFETCH) <<
                           PRE1_WOFFSET8_SHIFT) |
                          ((size - PRE1_TLHPCNT_PREFETCH) <<
                           PRE1_TLHPCNT_SHIFT);
            c->ccb_Width = size;
            c->ccb_Height = rows;
            if (last != NULL)
                last->ccb_NextPtr = c;
            else
                first = c;
            last = c;
        }
    }
    if (last != NULL) {
        last->ccb_NextPtr = NULL;
        last->ccb_Flags |= CCB_LAST;
    }
    return first;
}

CCB *sv_cels(const SvSprite *list, int n, int sx, int sy)
{
    return make_cels(list, n, sx, sy, 0);
}

CCB *sv_cels_small(const SvSprite *list, int n, int sx, int sy)
{
    return make_cels(list, n, sx, sy, 1);
}
