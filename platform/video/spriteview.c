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
 */
#include "spriteview.h"
#include "sprites.h"

#include "blockfile.h"
#include "mem.h"

#define SV_FLAGS (CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | \
                  CCB_LDPRS | CCB_LDPPMP | CCB_CCBPRE | CCB_YOXY | \
                  CCB_ACW | CCB_ACCW | CCB_ACE | CCB_USEAV | CCB_NOBLK)

static unsigned char *pictures;
static u16 *plut;
static CCB cels[SV_MAX];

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
    for (i = 0; i < SV_MAX; i++) {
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

CCB *sv_cels(const SvSprite *list, int n, int sx, int sy)
{
    CCB *first = NULL, *last = NULL;
    int i, used = 0;

    for (i = 0; i < n && used < SV_MAX; i++) {
        const SvSprite *s = &list[i];
        int size, x, y;
        CCB *c;

        if (s->type < 1 || s->type > 8 || s->frame < 1 ||
            s->frame > sprite_count[s->type])
            continue;
        size = sprite_size[s->type];
        x = s->x - sx;
        y = s->y - sy;
        if (x <= -size || y <= -size || x >= 320 || y >= 240)
            continue;
        c = &cels[used++];
        c->ccb_Flags = SV_FLAGS | (first == NULL ? CCB_LDPLUT : 0);
        c->ccb_SourcePtr =
            (CelData *)(pictures + sprite_start[s->type][s->frame]);
        c->ccb_XPos = (Coord)(x * 65536L);
        c->ccb_YPos = (Coord)(y * 65536L);
        c->ccb_PRE0 = PRE0_BPP_4 |
                      ((size - PRE0_VCNT_PREFETCH) << PRE0_VCNT_SHIFT);
        c->ccb_PRE1 = PRE1_TLLSB_PDC0 |
                      ((size / 8 - PRE1_WOFFSET_PREFETCH) <<
                       PRE1_WOFFSET8_SHIFT) |
                      ((size - PRE1_TLHPCNT_PREFETCH) << PRE1_TLHPCNT_SHIFT);
        c->ccb_Width = size;
        c->ccb_Height = size;
        if (last != NULL)
            last->ccb_NextPtr = c;
        else
            first = c;
        last = c;
    }
    if (last != NULL) {
        last->ccb_NextPtr = NULL;
        last->ccb_Flags |= CCB_LAST;
    }
    return first;
}
