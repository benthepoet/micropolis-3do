/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * M0a boot test: shows the original Micropolis tile sheet on the 3DO.
 *
 * The 960 tiles from ref/micropolis-activity/images/tiles.xpm are on the
 * disc as four 320x224 cels of 20x14 tiles (tilepages.py, then 3it). The
 * D-pad or A/B turn the page. The bottom line shows the tile range and a
 * count of displayed frames, so a frozen picture is easy to tell from a
 * running program.
 *
 * DisplayScreen() does not wait for the vertical blank, so each pass
 * waits for one (WaitVBL) before drawing into the other buffer, which is
 * on screen until then. Without the wait the buffer being cleared is
 * still visible, and the picture flickers.
 *
 * Spike code, not part of core/ or platform/. It uses the devkit's
 * Portfolio 2.5 libraries as the devkit's own examples do.
 */
#include "types.h"
#include "celutils.h"
#include "controlpad.h"
#include "displayutils.h"
#include "event.h"
#include "graphics.h"
#include "operror.h"
#include "stdio.h"

#define SCREEN_W 320
#define SCREEN_H 240
#define PAGE_H 224
#define NPAGES 4
#define TILES_PER_PAGE 280
#define NTILES 960

static ScreenContext sc;
static CCB *pages[NPAGES];

static void fill(Item bitmap, int x0, int y0, int x1, int y1, Color c)
{
    GrafCon gc;
    Rect r;

    r.rect_XLeft = x0;
    r.rect_YTop = y0;
    r.rect_XRight = x1;
    r.rect_YBottom = y1;
    SetFGPen(&gc, c);
    FillRect(bitmap, &gc, &r);
}

static void text(Item bitmap, int x, int y, const char *s, Color c)
{
    GrafCon gc;

    SetFGPen(&gc, c);
    SetBGPen(&gc, MakeRGB15(0, 0, 0));
    MoveTo(&gc, x, y);
    DrawText8(&gc, bitmap, (const u8 *)s);
}

/* Shows a message on both screens and stops. */
static void fail(const char *what, Err err)
{
    int i;

    printf("boot test: %s (%d)\n", what, (int)err);
    if (err < 0)
        PrintfSysErr(err);
    for (i = 0; i < 2; i++) {
        Item bm = sc.sc_BitmapItems[i];
        fill(bm, 0, 0, SCREEN_W, SCREEN_H, MakeRGB15(12, 0, 0));
        text(bm, 16, 100, "Micropolis boot test failed:", MakeRGB15(31, 31, 31));
        text(bm, 16, 116, what, MakeRGB15(31, 31, 0));
    }
    DisplayScreen(sc.sc_Screens[0], 0);
    for (;;)
        DisplayScreen(sc.sc_Screens[0], 0);
}

int main(int argc, char **argv)
{
    static const char *const files[NPAGES] = {
        "tiles/page0.cel", "tiles/page1.cel",
        "tiles/page2.cel", "tiles/page3.cel"
    };
    char line[64];
    unsigned long frames = 0;
    int page = 0;
    int cur = 0;
    int i;
    Item vbl;
    Err err;

    (void)argc;
    (void)argv;

    err = CreateBasicDisplay(&sc, DI_TYPE_DEFAULT, 2);
    if (err < 0) {
        printf("boot test: CreateBasicDisplay failed: ");
        PrintfSysErr(err);
        return (int)err;
    }
    err = InitControlPad(1);
    if (err < 0)
        fail("InitControlPad failed", err);
    vbl = GetVBLIOReq();
    if (vbl < 0)
        fail("GetVBLIOReq failed", vbl);

    for (i = 0; i < NPAGES; i++) {
        pages[i] = LoadCel((char *)files[i], MEMTYPE_CEL);
        if (pages[i] == NULL)
            fail(files[i], 0);
        pages[i]->ccb_XPos = 0;
        pages[i]->ccb_YPos = 0;
        pages[i]->ccb_NextPtr = NULL;
        pages[i]->ccb_Flags |= CCB_LAST;
    }

    for (;;) {
        Item bm = sc.sc_BitmapItems[cur];
        u32 buttons = 0;
        int first = page * TILES_PER_PAGE;
        int last = first + TILES_PER_PAGE - 1;

        if (last > NTILES - 1)
            last = NTILES - 1;

        DrawCels(bm, pages[page]);
        fill(bm, 0, PAGE_H, SCREEN_W, SCREEN_H, MakeRGB15(0, 0, 0));
        sprintf(line, "Tiles %3d-%3d  page %d/%d  frame %lu",
                first, last, page + 1, NPAGES, frames);
        text(bm, 8, PAGE_H + 4, line, MakeRGB15(31, 31, 31));

        DisplayScreen(sc.sc_Screens[cur], 0);
        WaitVBL(vbl, 1);
        cur = !cur;
        frames++;

        err = DoControlPad(1, &buttons, 0);
        if (err < 0)
            fail("DoControlPad failed", err);
        if (buttons & (ControlRight | ControlA))
            page = (page + 1) % NPAGES;
        if (buttons & (ControlLeft | ControlB))
            page = (page + NPAGES - 1) % NPAGES;
    }
}
