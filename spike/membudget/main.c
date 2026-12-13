/* SPDX-License-Identifier: GPL-3.0-or-later */
/* M0b budget probe: how much memory a 3DO program has, what the display
 * and the audio folio take from it, and how many palette entries a coded
 * cel can use. Results go to the debug output (docs/BUDGETS.md).
 */
#include "types.h"
#include "kernel.h"
#include "mem.h"
#include "debug.h"
#include "graphics.h"
#include "displayutils.h"
#include "celutils.h"
#include "hardware.h"
#include "audio.h"
#include "string.h"
#include "operror.h"

static ScreenContext sc;
static u16 plut[64];

/* Free bytes: whole system pages, plus what the task already holds. */
static void report(const char *when)
{
    MemInfo d, v;

    AvailMem(&d, MEMTYPE_DRAM);
    AvailMem(&v, MEMTYPE_VRAM);
    kprintf("budget: %s\n", when);
    kprintf("budget:   DRAM free %d, largest %d, task %d\n",
            (int)d.minfo_SysFree, (int)d.minfo_SysLargest,
            (int)d.minfo_TaskFree);
    kprintf("budget:   VRAM free %d, largest %d, task %d\n",
            (int)v.minfo_SysFree, (int)v.minfo_SysLargest,
            (int)v.minfo_TaskFree);
}

/* A mixer, its output, and as many voices as the DSP takes. */
static void voices(char *name, char *needs)
{
    Item mixer, shared, voice[8];
    int i, n;

    shared = needs ? LoadInsTemplate(needs, 0) : 0;
    if (shared < 0)
        PrintfSysErr(shared);
    mixer = LoadInstrument("mixer8x2.dsp", 0, 100);
    if (mixer < 0)
        PrintfSysErr(mixer);
    for (n = 0; n < 8; n++) {
        voice[n] = LoadInstrument(name, 0, 100);
        if (voice[n] < 0) {
            PrintfSysErr(voice[n]);
            break;
        }
    }
    kprintf("budget: %s: %d voices with a mixer\n", name, n);
    report("with them loaded");
    for (i = 0; i < n; i++)
        UnloadInstrument(voice[i]);
    UnloadInstrument(mixer);
    if (needs && shared >= 0)
        UnloadInsTemplate(shared);
}

/* Draw a 16x16 coded cel holding every pixel value once or more, with 64
 * different palette entries, and count the colours that appear. */
static void palette(int bpp)
{
    static u16 seen[256];
    CCB *cel;
    unsigned char *row;
    int x, y, b, v, i, n, high;
    u16 c;

    cel = CreateCel(16, 16, bpp, CREATECEL_CODED, NULL);
    if (cel == NULL) {
        kprintf("budget: no %d-bit cel\n", bpp);
        return;
    }
    cel->ccb_PLUTPtr = (void *)plut;
    cel->ccb_Flags |= CCB_LDPLUT | CCB_NOBLK | CCB_BGND | CCB_LAST;
    for (y = 0; y < 16; y++) {
        row = (unsigned char *)cel->ccb_SourcePtr + y * ((16 * bpp + 31) / 32) * 4;
        memset(row, 0, (size_t)((16 * bpp + 31) / 32) * 4);
        for (x = 0; x < 16; x++) {
            v = y * 16 + x;
            for (b = 0; b < bpp; b++)
                if (v >> (bpp - 1 - b) & 1)
                    row[(x * bpp + b) >> 3] |= 0x80 >> ((x * bpp + b) & 7);
        }
    }
    cel->ccb_XPos = 32 << 16;
    cel->ccb_YPos = 32 << 16;
    DrawCels(sc.sc_BitmapItems[0], cel);
    n = 0;
    high = -1;
    for (y = 0; y < 16; y++)
        for (x = 0; x < 16; x++) {
            c = *(u16 *)GetPixelAddress(sc.sc_Screens[0], 32 + x, 32 + y) & 0x7fff;
            for (i = 0; i < n && seen[i] != c; i++)
                ;
            if (i == n)
                seen[n++] = c;
            for (i = 0; i < 64; i++)
                if ((plut[i] & 0x7fff) == c && i > high)
                    high = i;
        }
    kprintf("budget: %d-bit coded cel: %d colours, highest palette entry %d\n",
            bpp, n, high);
}

int main(void)
{
    int i;

    report("at start");
    OpenGraphicsFolio();
    if (CreateBasicDisplay(&sc, DI_TYPE_DEFAULT, 2) < 0)
        kprintf("budget: no display\n");
    report("with a two-screen display");
    for (i = 0; i < 64; i++)
        plut[i] = (u16)MakeRGB15(1 + (i & 15), 1 + (i >> 4), 5);
    palette(4);
    palette(6);
    palette(8);
    report("after the palette test");
    i = (int)OpenAudioFolio();
    if (i < 0)
        kprintf("budget: no audio, error %x\n", i);
    report("with the audio folio open");
    voices("halfmonosample.dsp", NULL);
    voices("dcsqxdhalfmono.dsp", NULL);
    voices("dcsqxdvarmono.dsp", NULL);
    voices("adpcmhalfmono.dsp", "decodeadpcm.dsp");
    voices("adpcmvarmono.dsp", "decodeadpcm.dsp");
    kprintf("budget: done\n");
    for (;;)
        WaitVBL(GetVBLIOReq(), 60);
    return 0;
}
