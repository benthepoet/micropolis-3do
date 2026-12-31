/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 3DO title, Start screen, its list of cities and the briefings (startview.h).
 *
 * The two lists are one 16-colour picture each, with nothing chosen. The chosen
 * row is that part of the picture again, in other colours, and so are the
 * levels that aren't. Everything is drawn each time something changes: about
 * a screen and a third of plain cels.
 *
 * The briefing makes the whole map darker by mixing with the screen, which
 * docs/DRAWING.md warns of. It is drawn twice, once for each screen, with no
 * city running, and then not again. A darker palette would have to be made for
 * each kind of tile cel, to save a wait of some ms that comes after a reading
 * of the disc.
 */
#include "startview.h"
#include "bars.h"
#include "citymap.h"
#include "mapview.h"
#include "text.h"
#include "startart.h"

#include "mem.h"

#define HEADER ((long)sizeof(Picture) - 4)
/* The order of tools/ui/startart.py's LISTS. */
#define C_PANEL 0
#define C_WHITE 2
#define C_GREY 3
#define C_DIM 4
#define C_YELLOW 5
#define C_SELECT 7

/* mockups.py's start and load. */
#define ROW_X 16
#define ROW_W 152
#define ROW_H 13
#define SMALL_X 176
#define SMALL_Y 33
#define SMALL_W 118                  /* the frame covers the last 2 columns */
#define LEVEL_X 176
#define LEVEL_W 56
#define LEVEL_H 9
#define KEYS_Y 210
#define KEYS_H 12
#define ERROR_Y 194
#define BRIEF_AT (40 * 16)

#define FLAGS (CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | \
               CCB_LDPRS | CCB_LDPPMP | CCB_CCBPRE | CCB_YOXY | CCB_ACW | \
               CCB_ACCW | CCB_ACE | CCB_BGND | CCB_NOBLK)
/* Half of the screen's pixel, and nothing of the cel's. */
#define HALF (PPMPC_1S_CFBD | PPMPC_MS_CCB | PPMPC_MF_4 | PPMPC_SF_8 | \
              PPMPC_2S_0)

static u32 *small;                   /* a word is two pixels of a row */
static u32 panel[2] = { (u32)BARS_PANEL << 16, 0 };
static u32 picked[8], unmarked[8];   /* the lists' other colours */
static CCB back, row, level[2], pic, cover, shade;
static Text error;

static int row_words(const Picture *p)
{
    return ((int)p->w * (int)p->bits + 31) / 32;
}

/* The part of p at (x, y), w by h, drawn at the same place of the screen as it
 * has in the whole. x must be on a word. */
static void part(CCB *c, const Picture *p, const u32 *colours, int x, int y,
                 int w, int h)
{
    int words = row_words(p);

    c->ccb_Flags = FLAGS | (p->bits == 4 ? CCB_LDPLUT : 0);
    c->ccb_SourcePtr = (CelData *)(p->pixels + (long)y * words +
                                   x * (int)p->bits / 32);
    c->ccb_PLUTPtr = (void *)colours;
    c->ccb_XPos = (Coord)(((int)p->x + x) * 65536L);
    c->ccb_YPos = (Coord)(((int)p->y + y) * 65536L);
    c->ccb_HDX = 1 << 20;
    c->ccb_VDY = 1 << 16;
    c->ccb_PIXC = 0x1F001F00;
    c->ccb_PRE0 = (p->bits == 4 ? PRE0_BPP_4 : PRE0_LINEAR | PRE0_BPP_16) |
                  ((h - PRE0_VCNT_PREFETCH) << PRE0_VCNT_SHIFT);
    c->ccb_PRE1 = PRE1_TLLSB_PDC0 |
                  ((words - PRE1_WOFFSET_PREFETCH) <<
                   (p->bits == 4 ? PRE1_WOFFSET8_SHIFT :
                    PRE1_WOFFSET10_SHIFT)) |
                  ((w - PRE1_TLHPCNT_PREFETCH) << PRE1_TLHPCNT_SHIFT);
    c->ccb_Width = w;
    c->ccb_Height = h;
}

/* A picture's colour, and the same colours with one put in another's place. */
static u32 colour(const u32 *c, int i)
{
    return i % 2 ? c[i / 2] & 0xFFFF : c[i / 2] >> 16;
}

static void swap(u32 *c, int i, u32 by)
{
    c[i / 2] = i % 2 ? (c[i / 2] & 0xFFFF0000UL) | by :
               (c[i / 2] & 0xFFFF) | by << 16;
}

static CCB *add(CCB *last, CCB *c)
{
    if (last != NULL)
        last->ccb_NextPtr = c;
    c->ccb_Flags &= ~CCB_LAST;
    return c;
}

static void draw(Item bitmap, CCB *first, CCB *last)
{
    last->ccb_Flags |= CCB_LAST;
    last->ccb_NextPtr = NULL;
    DrawCels(bitmap, first);
}

Err sp_init(const char **what)
{
    *what = "memory for the small map";
    small = (u32 *)AllocMem((s32)MV_WORLD_X * MV_WORLD_Y * 2, MEMTYPE_VRAM);
    if (small == NULL)
        return -1;
    *what = "";
    bars_plain(&cover, panel);
    bars_stretch(&cover, SP_BACK_X, KEYS_Y, 320 - SP_BACK_X, KEYS_H);
    bars_plain(&shade, panel);
    bars_stretch(&shade, 0, 0, 320, 240);
    shade.ccb_PIXC = (u32)HALF << 16 | HALF;
    bars_plain(&pic, small);
    pic.ccb_XPos = (Coord)(SMALL_X * 65536L);
    pic.ccb_YPos = (Coord)(SMALL_Y * 65536L);
    pic.ccb_HDX = 1 << 20;
    pic.ccb_VDY = 1 << 16;
    pic.ccb_PRE0 = PRE0_LINEAR | PRE0_BPP_16 |
                   ((MV_WORLD_Y - PRE0_VCNT_PREFETCH) << PRE0_VCNT_SHIFT);
    pic.ccb_PRE1 = PRE1_TLLSB_PDC0 |
                   ((MV_WORLD_X / 2 - PRE1_WOFFSET_PREFETCH) <<
                    PRE1_WOFFSET10_SHIFT) |
                   ((SMALL_W - PRE1_TLHPCNT_PREFETCH) << PRE1_TLHPCNT_SHIFT);
    pic.ccb_Width = SMALL_W;
    pic.ccb_Height = MV_WORLD_Y;
    text_place(&error, ROW_X, ERROR_Y, TX_LEFT, TX_RED);
    return 0;
}

int sp_whole(const Picture *p, long size)
{
    return size > HEADER && p->w >= 1 && p->w <= 320 && p->h >= 1 &&
           p->h <= 240 && (p->bits == 4 || p->bits == 16) &&
           size == HEADER + 4L * row_words(p) * (long)p->h;
}

void sp_small(const unsigned short *map)
{
    const u32 *art = cm_tiles();
    int x, y;

    for (x = 0; x < MV_WORLD_X; x += 2) {
        /* Two tiles of a column a word: this ARM has no 16-bit load. */
        const u32 *left = (const u32 *)(map + x * MV_WORLD_Y);
        const u32 *right = left + MV_WORLD_Y / 2;
        u32 *to = small + x / 2;

        for (y = 0; y < MV_WORLD_Y; y += 2) {
            u32 a = *left++, b = *right++;

            to[0] = (CM_FIRST(art, a >> 16) & 0xFFFF0000UL) |
                    CM_FIRST(art, b >> 16) >> 16;
            to[MV_WORLD_X / 2] = (CM_FIRST(art, a) & 0xFFFF0000UL) |
                                 CM_FIRST(art, b) >> 16;
            to += MV_WORLD_X;
        }
    }
}

void sp_title(Item bitmap, const Picture *title)
{
    part(&back, title, title->colours, 0, 0, (int)title->w, (int)title->h);
    draw(bitmap, &back, &back);
}

void sp_list(Item bitmap, const SpList *l)
{
    const Picture *p = l->back;
    CCB *last;
    int i, n = 0, y = l->cities ? sp_rows[0] + l->row * ROW_H :
                      sp_rows[l->row];

    part(&back, p, p->colours, 0, 0, (int)p->w, (int)p->h);
    last = add(NULL, &back);
    if (l->small)
        last = add(last, &pic);
    for (i = 0; i < 8; i++)
        picked[i] = unmarked[i] = p->colours[i];
    swap(picked, C_PANEL, colour(p->colours, C_SELECT));
    swap(picked, C_GREY, colour(p->colours, C_YELLOW));
    part(&row, p, picked, ROW_X, y - 2, ROW_W, ROW_H);
    last = add(last, &row);
    if (!l->cities) {
        swap(unmarked, C_WHITE, colour(p->colours, C_DIM));
        swap(unmarked, C_YELLOW, colour(p->colours, C_PANEL));
        for (i = 0; i < 3; i++)
            if (i != l->level) {
                part(&level[n], p, unmarked, LEVEL_X, sp_levels[i], LEVEL_W,
                     LEVEL_H);
                last = add(last, &level[n++]);
            }
        if (!l->way_back)
            last = add(last, &cover);
    }
    text_write(&error, l->error);
    if (l->error[0] != 0)
        last = add(last, &error.cel);
    draw(bitmap, &back, last);
}

void sp_brief(Item bitmap, const Picture *brief, const unsigned short *map)
{
    mv_animate(NULL, 0);
    mv_blink(0);
    mv_overlay(NULL);
    mv_follow(NULL);
    mv_draw(bitmap, map, BRIEF_AT, BRIEF_AT);
    part(&back, brief, brief->colours, 0, 0, (int)brief->w, (int)brief->h);
    add(add(NULL, &shade), &back);
    draw(bitmap, &shade, &back);
}
