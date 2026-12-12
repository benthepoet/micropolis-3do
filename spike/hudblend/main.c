/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * HUD blend test (M1b): what do see-through HUD bars cost?
 *
 * Scrolls a busy city under six versions of the HUD and times the
 * drawing. Each run is the same 240 frames: 4 pixels a frame, right,
 * down, left, up.
 *
 *   No HUD
 *   Solid        one 16-bit cel a bar, over the whole map
 *   Solid, cut   the same, with the tiles wholly behind the bars left out
 *   1/4 mixed    the cel engine adds 1/4 of the screen to each bar pixel
 *   1/4 dark     the same picture without reading the screen: the tiles
 *                behind the bars use a darkened palette, and the text is
 *                a packed cel that holds nothing else
 *   1/4 dark+    the same, loading the palette once a row of tiles, not
 *                once a tile
 *
 * Then the results show on screen:
 *   A       next version      D-pad   scroll
 *   C       show or hide the results and the live drawing time
 */
#include "types.h"
#include "blockfile.h"
#include "controlpad.h"
#include "displayutils.h"
#include "event.h"
#include "graphics.h"
#include "mem.h"
#include "operror.h"
#include "string.h"
#include "stdio.h"
#include "timerutils.h"

/* The M1 map view, with its one DrawCels call routed through here so
   that tiles wholly behind solid bars can be left out. mv_draw sets or
   clears CCB_SKIP on every cel each frame, so nothing carries over. */
static void window_draw(Item bitmap, CCB *list);
#define DrawCels window_draw
#include "mapview.c"
#undef DrawCels

#define TOP_H 36
#define BOT_Y 208
#define BOT_H 32
#define HUD_BYTES (320L * (TOP_H + BOT_H) * 2)
#define CITY_BYTES 27120L
#define START_X 704
#define START_Y 640
#define RUN 240
#define VBL_US 16683UL

/* P = 1, the high half: the cel's pixel as it is.
   P = 0, the low half: frame buffer x 1/4 + the cel's pixel. */
#define OPAQUE 0x1F00UL
#define QUARTER (PPMPC_1S_CFBD | PPMPC_MS_CCB | PPMPC_MF_1 | PPMPC_SF_4 | \
                 PPMPC_2S_PDC)
#define HUD_PIXC ((OPAQUE << 16) | (QUARTER))

enum { NONE, SOLID, SOLID_CUT, GLASS, DARK, DARK_ROW, MODES };
static const char *const names[MODES] = {
    "No HUD", "Solid", "Solid, cut", "1/4 mixed", "1/4 dark", "1/4 dark+"
};

static ScreenContext sc;
static Item timer_io = -1, vbl;
static unsigned short citybuf[CITY_BYTES / 2];
static CCB bars[2][2];               /* [glass][top, bottom] */
static int mode;
static unsigned long avg_us[MODES], worst_us[MODES], missed[MODES];

/* The bars' see-through parts are rows 0 to 33 and 210 to 239. Rows 34,
   35, 208 and 209 are the bars' solid lines, so it doesn't matter which
   palette the tiles under those use. */
#define DARK_TOP 34
#define DARK_BOT 210
#define EDGE_H 2

static u16 *dark;                    /* the tile palette, darkened; [16] is
                                        black, darkened */
static CCB halves[2][COLS];          /* the dark part of a split row */
static CCB ink[2];                   /* the bars' text and lines */

#define PRE0_ROWS(n) \
    (PRE0_BPP_4 | (((n) - PRE0_VCNT_PREFETCH) << PRE0_VCNT_SHIFT))

/* Draws rows from..from+n-1 of the tile in src at (its x, y + from). */
static void part(CCB *c, CelData *src, int y, int from, int n)
{
    c->ccb_SourcePtr = (CelData *)((unsigned char *)src + from * 8);
    c->ccb_YPos = (Coord)((y + from) * 65536L);
    c->ccb_PRE0 = PRE0_ROWS(n);
}

/* Gives the tiles behind the bars the dark palette. A row of tiles that
   crosses a bar's edge is drawn as two parts: the light one in its own
   cel, the dark one in halves[]. mv_draw has just set every cel's
   source, place and CCB_SKIP; the palette and height are set here for
   every row that can touch a bar. */
static void darken(void)
{
    int r, c, i;

    for (i = 0; i < 2; i++)
        for (c = 0; c < COLS; c++)
            halves[i][c].ccb_Flags |= CCB_SKIP;
    for (r = 0; r < ROWS; r++) {
        CCB *cel = &cels[r * COLS];
        int y = (int)(cel->ccb_YPos >> 16);
        int bottom = r >= ROWS / 2;
        int d0, dn, l0, ln;          /* dark and light: first row, count */

        if (cel->ccb_Flags & CCB_SKIP)
            y = (int)(cel[1].ccb_YPos >> 16);   /* left of the map */
        if (mode == DARK_ROW) {
            cel->ccb_Flags |= CCB_LDPLUT;
            if (cel->ccb_Flags & CCB_SKIP)
                cel[1].ccb_Flags |= CCB_LDPLUT;
            else
                cel[1].ccb_Flags &= ~CCB_LDPLUT;
        }
        if (r >= 4 && r < ROWS - 4)
            continue;                /* never touches a bar */
        d0 = l0 = 0;
        dn = ln = 0;
        if (!bottom) {
            if (y + 16 <= DARK_TOP + EDGE_H)
                dn = 16;
            else if (y >= DARK_TOP)
                ln = 16;
            else {
                dn = DARK_TOP - y;
                l0 = DARK_TOP + EDGE_H - y;
                ln = 16 - l0;
            }
        } else {
            if (y + 16 <= DARK_BOT)
                ln = 16;
            else if (y >= DARK_BOT - EDGE_H)
                dn = 16;
            else {
                ln = DARK_BOT - EDGE_H - y;
                d0 = DARK_BOT - y;
                dn = 16 - d0;
            }
        }
        for (c = 0; c < COLS; c++, cel++) {
            CelData *src = cel->ccb_SourcePtr;

            cel->ccb_PLUTPtr = ln ? plut : dark;
            if (dn == 16 || ln == 16) {
                cel->ccb_PRE0 = TILE_PRE0;
                continue;
            }
            if (cel->ccb_Flags & CCB_SKIP)
                continue;
            part(&halves[bottom][c], src, y, d0, dn);
            halves[bottom][c].ccb_XPos = cel->ccb_XPos;
            halves[bottom][c].ccb_Flags &= ~CCB_SKIP;
            part(cel, src, y, l0, ln);
        }
    }
}

static int view_x, view_y;           /* what mv_draw was given */

static void tint(Item bitmap, int x0, int y0, int x1, int y1)
{
    GrafCon gc;
    Rect rect;

    rect.rect_XLeft = x0;
    rect.rect_YTop = y0;
    rect.rect_XRight = x1;
    rect.rect_YBottom = y1;
    /* The colour twice: two pixels a word. */
    SetFGPen(&gc, (Color)(((unsigned long)dark[16] << 16) | dark[16]));
    FillRect(bitmap, &gc, &rect);
}

/* Past the map's edge there are no tiles, only mv_draw's black. Tints
   it behind the bars. As in mv_draw, each strip reaches a pixel under
   the tiles, which are drawn next. */
static void tint_outside(Item bitmap)
{
    int right = MV_WORLD_X * 16 - view_x, bottom = MV_WORLD_Y * 16 - view_y;

    if (view_x < 0) {
        tint(bitmap, 0, 0, -view_x + 1, DARK_TOP);
        tint(bitmap, 0, DARK_BOT, -view_x + 1, MV_SCREEN_H);
    }
    if (right < MV_SCREEN_W) {
        tint(bitmap, right - 1, 0, MV_SCREEN_W, DARK_TOP);
        tint(bitmap, right - 1, DARK_BOT, MV_SCREEN_W, MV_SCREEN_H);
    }
    if (view_y < 0)
        tint(bitmap, 0, 0, MV_SCREEN_W, -view_y + 1);
    if (bottom < MV_SCREEN_H)
        tint(bitmap, 0, bottom - 1, MV_SCREEN_W, MV_SCREEN_H);
}

/* Puts the tile cels in the state the new version starts from. */
static void set_mode(int m)
{
    int i, is_dark = m == DARK || m == DARK_ROW;

    mode = m;
    for (i = 0; i < COLS * ROWS; i++) {
        cels[i].ccb_PLUTPtr = plut;
        cels[i].ccb_PRE0 = TILE_PRE0;
        if (m == DARK_ROW && i % COLS > 1)
            cels[i].ccb_Flags &= ~CCB_LDPLUT;
        else
            cels[i].ccb_Flags |= CCB_LDPLUT;
    }
    /* Tiles, dark parts and text go to the cel engine as one list. */
    if (is_dark)
        cels[COLS * ROWS - 1].ccb_Flags &= ~CCB_LAST;
    else
        cels[COLS * ROWS - 1].ccb_Flags |= CCB_LAST;
    cels[COLS * ROWS - 1].ccb_NextPtr = is_dark ? &halves[0][0] : NULL;
}

static void window_draw(Item bitmap, CCB *list)
{
    int i;

    if (mode == DARK || mode == DARK_ROW) {
        tint_outside(bitmap);
        darken();
    }

    if (mode == SOLID_CUT)
        for (i = 0; i < COLS * ROWS; i++) {
            s32 y = cels[i].ccb_YPos >> 16;

            if (y + 16 <= TOP_H || y >= BOT_Y)
                cels[i].ccb_Flags |= CCB_SKIP;
        }
    DrawCels(bitmap, list);
}

static unsigned long now_us(void)
{
    u32 s = 0, us = 0;

    GetUSecTime(timer_io, &s, &us);
    return (unsigned long)s * 1000000UL + (unsigned long)us;
}

static void text(Item bm, int row, const char *s)
{
    GrafCon gc;

    SetFGPen(&gc, MakeRGB15(31, 31, 31));
    SetBGPen(&gc, MakeRGB15(1, 1, 1));
    MoveTo(&gc, 16, 70 + row * 10);
    DrawText8(&gc, bm, (const u8 *)s);
}

static void fail(const char *what)
{
    printf("hudblend: failed: %s\n", what);
    text(sc.sc_BitmapItems[0], 0, "hudblend failed:");
    text(sc.sc_BitmapItems[0], 1, what);
    for (;;)
        DisplayScreen(sc.sc_Screens[0], 0);
}

/* want: the size the file must have, or 0 for any. */
static void *load(const char *name, long want)
{
    s32 size = 0;
    void *p = LoadFile((char *)name, &size, MEMTYPE_CEL);

    if (p == NULL || (want != 0 && size != want))
        fail(name);
    return p;
}

static void bar(CCB *c, unsigned char *data, int y, int h, CCB *next)
{
    memset(c, 0, sizeof *c);
    c->ccb_Flags = CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE |
                   CCB_LDPRS | CCB_LDPPMP | CCB_CCBPRE | CCB_YOXY |
                   CCB_ACW | CCB_ACCW | CCB_ACE | CCB_BGND | CCB_NOBLK;
    if (next == NULL)
        c->ccb_Flags |= CCB_LAST;
    c->ccb_NextPtr = next;
    c->ccb_SourcePtr = (CelData *)data;
    c->ccb_YPos = (Coord)(y * 65536L);
    c->ccb_HDX = 1 << 20;
    c->ccb_VDY = 1 << 16;
    c->ccb_PIXC = HUD_PIXC;
    c->ccb_PRE0 = PRE0_LINEAR | PRE0_BPP_16 |
                  ((h - PRE0_VCNT_PREFETCH) << PRE0_VCNT_SHIFT);
    c->ccb_PRE1 = PRE1_TLLSB_PDC0 |
                  ((320 / 2 - PRE1_WOFFSET_PREFETCH) << PRE1_WOFFSET10_SHIFT) |
                  ((320 - PRE1_TLHPCNT_PREFETCH) << PRE1_TLHPCNT_SHIFT);
    c->ccb_Width = 320;
    c->ccb_Height = h;
}

static void hud(int glass, const char *file)
{
    unsigned char *d = (unsigned char *)load(file, HUD_BYTES);

    bar(&bars[glass][0], d, 0, TOP_H, &bars[glass][1]);
    bar(&bars[glass][1], d + 320L * TOP_H * 2, BOT_Y, BOT_H, NULL);
}

static void dark_hud(void)
{
    static const char *const files[2] = { "hud/ink.top", "hud/ink.bottom" };
    u16 *colours = (u16 *)load("hud/ink.plut", 32);
    int i, c;

    dark = (u16 *)load("hud/tiles.dark", 34);
    for (i = 0; i < 2; i++) {
        CCB *k = &ink[i];

        for (c = 0; c < COLS; c++) {
            CCB *h = &halves[i][c];

            *h = cels[0];
            h->ccb_PLUTPtr = dark;
            h->ccb_NextPtr = c + 1 < COLS ? h + 1
                                          : i ? &ink[0] : &halves[1][0];
        }
        *k = cels[0];
        /* Background pixels are left alone; packed data skips them. */
        k->ccb_Flags = (k->ccb_Flags & ~CCB_BGND) | CCB_PACKED;
        k->ccb_SourcePtr = (CelData *)load(files[i], 0);
        k->ccb_PLUTPtr = colours;
        k->ccb_XPos = 0;
        k->ccb_YPos = (Coord)((i ? BOT_Y : 0) * 65536L);
        k->ccb_PRE0 = PRE0_ROWS(i ? BOT_H : TOP_H);
        k->ccb_Width = 320;
        k->ccb_Height = i ? BOT_H : TOP_H;
        k->ccb_NextPtr = i ? NULL : &ink[1];
    }
    ink[1].ccb_Flags |= CCB_LAST;
}

static unsigned long draw(Item bm, int sx, int sy)
{
    unsigned long t0 = now_us();

    view_x = sx;
    view_y = sy;
    mv_draw(bm, citybuf + 1560, sx, sy);
    if (mode == SOLID || mode == SOLID_CUT || mode == GLASS)
        DrawCels(bm, &bars[mode == GLASS][0]);
    return now_us() - t0;
}

static void run(void)
{
    static const int dx[4] = { 4, 0, -4, 0 }, dy[4] = { 0, 4, 0, -4 };
    unsigned long sum = 0, worst = 0, t0, gone;
    int i, sx = START_X, sy = START_Y;

    WaitVBL(vbl, 1);
    t0 = now_us();
    for (i = 0; i < RUN; i++) {
        unsigned long us = draw(sc.sc_BitmapItems[i & 1], sx, sy);

        sum += us;
        if (us > worst)
            worst = us;
        DisplayScreen(sc.sc_Screens[i & 1], 0);
        WaitVBL(vbl, 1);
        sx += dx[i / (RUN / 4)];
        sy += dy[i / (RUN / 4)];
    }
    gone = (now_us() - t0 + VBL_US / 2) / VBL_US;
    avg_us[mode] = sum / RUN;
    worst_us[mode] = worst;
    missed[mode] = gone > RUN ? gone - RUN : 0;
    printf("hudblend: %s: avg %lu us, worst %lu us, %lu fields for %d frames\n",
           names[mode], avg_us[mode], worst_us[mode], gone, RUN);
}

int main(int argc, char **argv)
{
    const char *what;
    char line[64];
    int show = 1, cur = 0, sx = START_X, sy = START_Y, i, frames = 0;
    unsigned long worst = 0, shown = 0;
    u32 held = 0;
    void *data;

    (void)argc;
    (void)argv;
    if (CreateBasicDisplay(&sc, DI_TYPE_DEFAULT, 2) < 0)
        return -1;
    vbl = GetVBLIOReq();
    timer_io = GetTimerIOReq();
    if (InitControlPad(1) < 0 || vbl < 0 || timer_io < 0)
        fail("pad, VBL or timer");
    if (mv_init(&what) < 0)
        fail(what);
    data = load("cities/kamakura.cty", CITY_BYTES);
    memcpy(citybuf, data, (size_t)CITY_BYTES);
    UnloadFile(data);
    hud(0, "hud/hud.solid");
    hud(1, "hud/hud.glass");

    dark_hud();

    for (i = 0; i < MODES; i++) {
        set_mode(i);
        run();
    }
    printf("hudblend: done\n");
    set_mode(NONE);

    for (;;) {
        Item bm = sc.sc_BitmapItems[cur];
        u32 buttons = 0, pressed;
        unsigned long us = draw(bm, sx, sy);

        if (us > worst)
            worst = us;
        if (++frames == 60) {
            shown = worst;
            worst = 0;
            frames = 0;
        }
        if (show) {
            text(bm, 0, "Draw ms     avg  worst  missed");
            for (i = 0; i < MODES; i++) {
                sprintf(line, "%-10s %2lu.%lu   %2lu.%lu   %lu", names[i],
                        avg_us[i] / 1000, avg_us[i] % 1000 / 100,
                        worst_us[i] / 1000, worst_us[i] % 1000 / 100,
                        missed[i]);
                text(bm, i + 1, line);
            }
            sprintf(line, "Now: %s, %lu.%lu worst", names[mode],
                    shown / 1000, shown % 1000 / 100);
            text(bm, MODES + 2, line);
            text(bm, MODES + 3, "A next   C hide text");
        }
        DisplayScreen(sc.sc_Screens[cur], 0);
        WaitVBL(vbl, 1);
        cur = !cur;
        if (DoControlPad(1, &buttons, ControlUp | ControlDown | ControlLeft |
                         ControlRight) < 0)
            fail("DoControlPad");
        pressed = buttons & ~held;
        held = buttons;
        if (buttons & ControlLeft)  sx -= 4;
        if (buttons & ControlRight) sx += 4;
        if (buttons & ControlUp)    sy -= 4;
        if (buttons & ControlDown)  sy += 4;
        if (sx < MV_MIN_SX) sx = MV_MIN_SX;
        if (sx > MV_MAX_SX) sx = MV_MAX_SX;
        if (sy < MV_MIN_SY) sy = MV_MIN_SY;
        if (sy > MV_MAX_SY) sy = MV_MAX_SY;
        if (pressed & ControlA) {
            printf("hudblend: live at (%d,%d): %s: worst %lu us\n", sx, sy,
                   names[mode], worst > shown ? worst : shown);
            set_mode((mode + 1) % MODES);
            worst = shown = 0;
            frames = 0;
        }
        if (pressed & ControlC)
            show = !show;
    }
}
