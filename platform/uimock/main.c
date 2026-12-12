/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * M1b: the interface mockups (tools/ui/mockups.py) shown one at a time,
 * so they can be judged on a CRT. Nothing here is the game's interface
 * code: each screen is a finished picture read from the disc.
 *
 *   R or right, L or left   next / previous screen
 *   C                       show or hide the drawing time
 *
 * The pictures are stored in the frame buffer's own layout, so drawing
 * one is a memcpy. It happens once per press, not every frame.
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

#include "screens.h"             /* generated: ui_files[], UI_COUNT */

#define SCREEN_BYTES (320L * 240L * 2L)

static ScreenContext sc;
static Item timer_io = -1;

static unsigned long now_us(void)
{
    u32 s = 0, us = 0;

    if (timer_io >= 0)
        GetUSecTime(timer_io, &s, &us);
    return (unsigned long)s * 1000000UL + (unsigned long)us;
}

static void text(Item bm, int y, const char *s)
{
    GrafCon gc;

    SetFGPen(&gc, MakeRGB15(31, 31, 31));
    SetBGPen(&gc, MakeRGB15(1, 1, 1));
    MoveTo(&gc, 16, y);
    DrawText8(&gc, bm, (const u8 *)s);
}

static void fail(const char *what, const char *detail)
{
    printf("uimock: %s %s\n", what, detail);
    text(sc.sc_BitmapItems[0], 100, "uimock failed:");
    text(sc.sc_BitmapItems[0], 110, what);
    text(sc.sc_BitmapItems[0], 120, detail);
    for (;;)
        DisplayScreen(sc.sc_Screens[0], 0);
}

int main(int argc, char **argv)
{
    int n = 0, cur = 0, show = 0, redraw = 1;
    unsigned long us = 0;
    u32 held = 0;
    Item vbl;
    Err err;

    (void)argc;
    (void)argv;

    err = CreateBasicDisplay(&sc, DI_TYPE_DEFAULT, 2);
    if (err < 0) {
        printf("uimock: CreateBasicDisplay failed: ");
        PrintfSysErr(err);
        return (int)err;
    }
    if (InitControlPad(1) < 0)
        fail("InitControlPad failed", "");
    vbl = GetVBLIOReq();
    timer_io = GetTimerIOReq();
    if (vbl < 0 || timer_io < 0)
        fail("no VBL or timer", "");

    for (;;) {
        u32 buttons = 0, pressed;

        if (redraw) {
            s32 size = 0;
            void *data = LoadFile((char *)ui_files[n], &size, MEMTYPE_ANY);
            unsigned long t0;
            char line[40];

            if (data == NULL || size != SCREEN_BYTES)
                fail("Could not load", ui_files[n]);
            cur = !cur;
            t0 = now_us();
            memcpy(sc.sc_Bitmaps[cur]->bm_Buffer, data, (size_t)SCREEN_BYTES);
            us = now_us() - t0;
            UnloadFile(data);
            sprintf(line, "Draw %lu.%lu ms, once", us / 1000UL,
                    (us % 1000UL) / 100UL);
            if (show)
                text(sc.sc_BitmapItems[cur], 12, line);
            printf("uimock: %s: %s\n", ui_files[n], line);
            DisplayScreen(sc.sc_Screens[cur], 0);
            redraw = 0;
        }
        WaitVBL(vbl, 1);
        if (DoControlPad(1, &buttons, 0) < 0)
            fail("DoControlPad failed", "");
        pressed = buttons & ~held;
        held = buttons;
        if (pressed & (ControlRightShift | ControlRight)) {
            n = (n + 1) % UI_COUNT;
            redraw = 1;
        } else if (pressed & (ControlLeftShift | ControlLeft)) {
            n = (n + UI_COUNT - 1) % UI_COUNT;
            redraw = 1;
        } else if (pressed & ControlC) {
            show = !show;
            redraw = 1;
        }
    }
}
