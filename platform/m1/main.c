/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * M1: a static city on screen. A bundled city or scenario loads from
 * disc and scrolls with the D-pad across all 120x100 tiles. There is no
 * simulation yet.
 *
 * Controls:
 *   D-pad     scroll 4 pixels a frame; hold A for 16
 *   L / R     previous / next city
 *   X         jump to the next of the 5 check positions
 *   C         show or hide the status lines
 *
 * The status lines show the city, the scroll position, the loaded map's
 * checksum and whether it equals the reference's (expected.h, made by
 * tools/m1/expected.sh from the headless reference), and the longest a
 * frame's drawing took in the last second. With the status hidden the
 * screen is only the map, for comparison with tools/m1/render.py at the
 * same position.
 *
 * The status text is drawn into its own bitmap, at most every 8 frames
 * and only when it changes, and shown on each frame as one cel. Drawing
 * the text into the screen every frame cost enough to slow scrolling on
 * the FZ-1 (owner, PR #13).
 *
 * The city file is read into a display buffer here, in the platform
 * layer. The core's own loader (s_fileio.c's _load_file and loadFile)
 * is ported in M2's "City file load and save" group and replaces it.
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

#include "mapview.h"
#include "expected.h"

#define CITY_BYTES 27120L
#define MAP_OFFSET 1560          /* shorts of history before the map */
#define NCITIES ((int)(sizeof(m1_cities) / sizeof(m1_cities[0])))

/* Title-safe area: 16 px in from the sides and top, rows end by y 222
   (spike/fz1speed; overscan measured on the owner's CRT, PR #7). */
#define SAFE_X 16
#define SAFE_Y 16
#define ROW_H 10

/* The status bitmap: 4 rows of 36 characters, 8 x ROW_H pixels each,
   16-bit pixels in the bitmaps' left/right form (two rows interleaved
   pixel by pixel), shown by a cel that reads that form (PRE1_LRFORM).
   Pixels left at 0 are transparent, so the map shows around the rows. */
#define ST_ROWS 4
#define ST_W (36 * 8)                /* the cel's width */
#define ST_BW 320                    /* the bitmap's: Portfolio allows only
                                        some widths, and 288 isn't one */
#define ST_H (ST_ROWS * ROW_H)       /* ROW_H even, as the form needs */
#define ST_EVERY 8                   /* redraw at most every 8 frames */

static ScreenContext sc;
static unsigned short citybuf[CITY_BYTES / 2];

static u16 *st_buf;
static Item st_bm = -1;
static CCB st_cel;
static char st_text[ST_ROWS][64];    /* what the bitmap shows */
static Item timer_io = -1;

static const int checks[5][2] = {
    { MV_MIN_SX, MV_MIN_SY }, { 800, 600 }, { 333, 777 },
    { MV_MAX_SX, MV_MIN_SY }, { MV_MAX_SX, MV_MAX_SY }
};

static void fill(Item bm, int x0, int y0, int x1, int y1, Color c)
{
    GrafCon gc;
    Rect r;

    r.rect_XLeft = x0;
    r.rect_YTop = y0;
    r.rect_XRight = x1;
    r.rect_YBottom = y1;
    SetFGPen(&gc, c);
    FillRect(bm, &gc, &r);
}

static void text(Item bm, int row, const char *s, Color c)
{
    GrafCon gc;

    SetFGPen(&gc, c);
    SetBGPen(&gc, MakeRGB15(0, 0, 0));
    MoveTo(&gc, SAFE_X, SAFE_Y + row * ROW_H);
    DrawText8(&gc, bm, (const u8 *)s);
}

static unsigned long now_us(void)
{
    u32 s = 0, us = 0;

    if (timer_io >= 0)
        GetUSecTime(timer_io, &s, &us);
    return (unsigned long)s * 1000000UL + (unsigned long)us;
}

static int st_init(void)
{
    st_buf = (u16 *)AllocMem((s32)ST_BW * ST_H * 2, MEMTYPE_VRAM | MEMTYPE_FILL);
    if (st_buf == NULL) {
        printf("m1: AllocMem for the status bitmap failed\n");
        return -1;
    }
    st_bm = CreateBitmapVA(CBM_TAG_WIDTH, (u32)ST_BW, CBM_TAG_HEIGHT, (u32)ST_H,
                           CBM_TAG_BUFFER, (u32)st_buf, CBM_TAG_DONE);
    if (st_bm < 0) {
        printf("m1: CreateBitmap failed: ");
        PrintfSysErr(st_bm);
        return -1;
    }
    memset(&st_cel, 0, sizeof st_cel);
    st_cel.ccb_Flags = CCB_LAST | CCB_NPABS | CCB_SPABS | CCB_PPABS |
                       CCB_LDSIZE | CCB_LDPRS | CCB_LDPPMP | CCB_CCBPRE |
                       CCB_YOXY | CCB_ACW | CCB_ACCW | CCB_ACE | CCB_NOBLK;
    st_cel.ccb_SourcePtr = (CelData *)st_buf;
    st_cel.ccb_XPos = (Coord)(SAFE_X * 65536L);
    st_cel.ccb_YPos = (Coord)(SAFE_Y * 65536L);
    st_cel.ccb_HDX = 1 << 20;
    st_cel.ccb_VDY = 1 << 16;
    st_cel.ccb_PIXC = 0x1F001F00;
    st_cel.ccb_PRE0 = PRE0_LINEAR | PRE0_BPP_16 |
                      ((ST_H / 2 - PRE0_VCNT_PREFETCH) << PRE0_VCNT_SHIFT);
    st_cel.ccb_PRE1 = PRE1_LRFORM | PRE1_TLLSB_PDC0 |
                      ((ST_BW - PRE1_WOFFSET_PREFETCH) << PRE1_WOFFSET10_SHIFT) |
                      ((ST_W - PRE1_TLHPCNT_PREFETCH) << PRE1_TLHPCNT_SHIFT);
    st_cel.ccb_Width = ST_W;
    st_cel.ccb_Height = ST_H;
    return 0;
}

/* Draw the rows that changed into the status bitmap: clear the row to
   0 (transparent), then draw its text. DrawText8 with the system font
   draws light grey text on a dark grey box whatever the pens say (in
   Opera and on the FZ-1), so the pens set here have no visible effect;
   the words MATCH and DIFFERENT carry the result. ROW_H is
   even, so a row's lines are whole line pairs of the left/right form,
   one contiguous block of ST_BW * ROW_H pixels. While scrolling only the
   position row changes, so only it is drawn. */
static void st_redraw(char rows[ST_ROWS][64], const Color *colours)
{
    GrafCon gc;
    int i;

    for (i = 0; i < ST_ROWS; i++) {
        if (strcmp(rows[i], st_text[i]) == 0)
            continue;
        memset(st_buf + (long)i * ROW_H * ST_BW, 0, (size_t)ST_BW * ROW_H * 2);
        SetFGPen(&gc, colours[i]);
        SetBGPen(&gc, MakeRGB15(1, 1, 1));
        MoveTo(&gc, 0, i * ROW_H);
        DrawText8(&gc, st_bm, (const u8 *)rows[i]);
        strcpy(st_text[i], rows[i]);
    }
}

static void fail(const char *what, const char *detail)
{
    int i;

    printf("m1: %s %s\n", what, detail);
    for (i = 0; i < 2; i++) {
        Item bm = sc.sc_BitmapItems[i];
        fill(bm, 0, 0, MV_SCREEN_W, MV_SCREEN_H, MakeRGB15(12, 0, 0));
        text(bm, 8, "Micropolis M1 failed:", MakeRGB15(31, 31, 31));
        text(bm, 9, what, MakeRGB15(31, 31, 0));
        text(bm, 10, detail, MakeRGB15(31, 31, 0));
    }
    for (;;)
        DisplayScreen(sc.sc_Screens[0], 0);
}

/* 32-bit FNV-1a over the map in canonical form: Map[x][y] for x, then y,
   each as 2 bytes big-endian. The 3DO is big-endian, so that is the
   order of the bytes in memory. */
static unsigned long map_checksum(const unsigned short *map)
{
    unsigned long h = 2166136261UL;
    long i;

    for (i = 0; i < (long)MV_WORLD_X * MV_WORLD_Y; i++) {
        h = ((h ^ (unsigned long)(map[i] >> 8)) * 16777619UL) & 0xffffffffUL;
        h = ((h ^ (unsigned long)(map[i] & 0xff)) * 16777619UL) & 0xffffffffUL;
    }
    return h;
}

/* LoadFile, as for the tiles: it sizes its own buffer for the disc's
   block reads. LoadFileHere into a buffer of exactly the file's size
   failed in Opera. */
static unsigned long load_city(int n)
{
    s32 size = 0;
    void *data = LoadFile(m1_cities[n].file, &size, MEMTYPE_ANY);

    if (data == NULL || size != CITY_BYTES) {
        if (data != NULL)
            UnloadFile(data);
        fail("Could not load", m1_cities[n].file);
    }
    memcpy(citybuf, data, (size_t)CITY_BYTES);
    UnloadFile(data);
    return map_checksum(citybuf + MAP_OFFSET);
}

static int clamp(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

int main(int argc, char **argv)
{
    const char *what;
    char rows[ST_ROWS][64];
    Color colours[ST_ROWS];
    unsigned long sum, t0, worst = 0, shown_worst = 0;
    int city = 0, check = 0, show = 1, cur = 0, frames = 0;
    int since = ST_EVERY;            /* frames since the status was drawn */
    u32 held = 0;
    int sx = checks[1][0], sy = checks[1][1];
    Item vbl;
    Err err;

    (void)argc;
    (void)argv;

    err = CreateBasicDisplay(&sc, DI_TYPE_DEFAULT, 2);
    if (err < 0) {
        printf("m1: CreateBasicDisplay failed: ");
        PrintfSysErr(err);
        return (int)err;
    }
    if (InitControlPad(1) < 0)
        fail("InitControlPad failed", "");
    vbl = GetVBLIOReq();
    if (vbl < 0)
        fail("GetVBLIOReq failed", "");
    if (mv_init(&what) < 0)
        fail("Could not load", what);
    timer_io = GetTimerIOReq();
    if (timer_io < 0)
        fail("GetTimerIOReq failed", "");
    if (st_init() < 0)
        fail("Could not make the status bitmap", "");
    sum = load_city(city);

    for (;;) {
        Item bm = sc.sc_BitmapItems[cur];
        u32 buttons = 0;
        u32 pressed;
        int step;

        t0 = now_us();
        mv_draw(bm, citybuf + MAP_OFFSET, sx, sy);
        if (show) {
            int match = (sum == m1_cities[city].refsum);
            int i, changed = 0;

            sprintf(rows[0], "%d/%d %s", city + 1, NCITIES, m1_cities[city].label);
            colours[0] = MakeRGB15(31, 31, 0);
            sprintf(rows[1], "x %d y %d", sx, sy);
            colours[1] = MakeRGB15(31, 31, 31);
            sprintf(rows[2], "Map %08lx %s", sum, match ? "MATCH" : "DIFFERENT");
            colours[2] = match ? MakeRGB15(0, 31, 0) : MakeRGB15(31, 0, 0);
            sprintf(rows[3], "Draw %lu.%lu ms worst", shown_worst / 1000UL,
                    (shown_worst % 1000UL) / 100UL);
            colours[3] = MakeRGB15(20, 20, 20);
            for (i = 0; i < ST_ROWS; i++)
                if (strcmp(rows[i], st_text[i]) != 0)
                    changed = 1;
            if (changed && since >= ST_EVERY) {
                st_redraw(rows, colours);
                since = 0;
            }
            DrawCels(bm, &st_cel);
        }
        {
            unsigned long t = now_us() - t0;

            if (t > worst)
                worst = t;
        }
        if (++frames == 60) {
            shown_worst = worst;
            worst = 0;
            frames = 0;
        }
        since++;
        DisplayScreen(sc.sc_Screens[cur], 0);
        WaitVBL(vbl, 1);
        cur = !cur;

        err = DoControlPad(1, &buttons,
                           ControlUp | ControlDown | ControlLeft |
                           ControlRight | ControlA);
        if (err < 0)
            fail("DoControlPad failed", "");
        /* L, R, X and C act once per press. DoControlPad reports buttons
           outside its continuous mask only when they go down, but take
           the edge here too, so a held button never repeats. */
        pressed = buttons & ~held;
        held = buttons;
        step = (buttons & ControlA) ? 16 : 4;
        if (buttons & ControlLeft)
            sx -= step;
        if (buttons & ControlRight)
            sx += step;
        if (buttons & ControlUp)
            sy -= step;
        if (buttons & ControlDown)
            sy += step;
        sx = clamp(sx, MV_MIN_SX, MV_MAX_SX);
        sy = clamp(sy, MV_MIN_SY, MV_MAX_SY);
        if (pressed & (ControlLeftShift | ControlRightShift)) {
            city = (pressed & ControlRightShift)
                ? (city + 1) % NCITIES : (city + NCITIES - 1) % NCITIES;
            sum = load_city(city);
        }
        if (pressed & ControlX) {
            sx = checks[check][0];
            sy = checks[check][1];
            check = (check + 1) % 5;
        }
        if (pressed & ControlC)
            show = !show;
    }
}
