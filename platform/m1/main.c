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
 * tools/m1/expected.sh from the headless reference). With the status
 * hidden the screen is only the map, for comparison with
 * tools/m1/render.py at the same position.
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

static ScreenContext sc;
static unsigned short citybuf[CITY_BYTES / 2];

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
    char line[64];
    unsigned long sum;
    int city = 0, check = 0, show = 1, cur = 0;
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
    sum = load_city(city);

    for (;;) {
        Item bm = sc.sc_BitmapItems[cur];
        u32 buttons = 0;
        u32 pressed;
        int step;

        mv_draw(bm, citybuf + MAP_OFFSET, sx, sy);
        if (show) {
            int match = (sum == m1_cities[city].refsum);

            sprintf(line, "%d/%d %s", city + 1, NCITIES, m1_cities[city].label);
            text(bm, 0, line, MakeRGB15(31, 31, 0));
            sprintf(line, "x %d y %d", sx, sy);
            text(bm, 1, line, MakeRGB15(31, 31, 31));
            sprintf(line, "Map %08lx %s", sum, match ? "MATCH" : "DIFFERENT");
            text(bm, 2, line, match ? MakeRGB15(0, 31, 0) : MakeRGB15(31, 0, 0));
        }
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
