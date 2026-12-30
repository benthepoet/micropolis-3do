/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 3DO tools' screen (toolview.h).
 *
 * The icons are 8 bits a pixel, of which the low 5 are an index into 32
 * colours that all of them share (tools/ui/toolart.py). The panel covers all of
 * the screen but a thin edge. Only that edge is made darker by mixing with the
 * screen, which is slow (docs/DRAWING.md), and once.
 */
#include "toolview.h"
#include "bars.h"
#include "text.h"
#include "toolart.h"

#include "blockfile.h"
#include "mem.h"

#define TOOLS 18
#define ROWS 3

/* mockups.py's: the panel, its frame, and its lines. */
#define EDGE 0x2DB4
#define X 6
#define Y 8
#define W 308
#define H 222
#define LINE 2
#define AROUND 3                     /* the chosen icon's frame */
#define TEXT_Y 196
#define KEYS_Y 212

#define ICON_FLAGS (CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | \
                    CCB_LDPRS | CCB_LDPPMP | CCB_CCBPRE | CCB_YOXY | \
                    CCB_ACW | CCB_ACCW | CCB_ACE | CCB_USEAV | CCB_BGND | \
                    CCB_NOBLK)
/* Half of the screen's pixel, and nothing of the cel's. */
#define HALF (PPMPC_1S_CFBD | PPMPC_MS_CCB | PPMPC_MF_4 | PPMPC_SF_8 | \
              PPMPC_2S_0)

static u32 panel[2] = { (u32)BARS_PANEL << 16, 0 };
static u32 edge[2] = { (u32)EDGE << 16, 0 };
static u32 yellow[2] = { (u32)TX_YELLOW << 16, 0 };
static u32 grey[2] = { (u32)TX_GREY << 16, 0 };

static const unsigned char *icons;
static CCB shade[4], back[5], icon[TOOLS], chosen[4], key[2];
static Text name_text, price_text, key_text[4];
static CCB *last;                    /* while the list is made */

static void add(CCB *c)
{
    c->ccb_Flags &= ~CCB_LAST;
    if (last != NULL)
        last->ccb_NextPtr = c;
    last = c;
}

static void sides(CCB *c, int x, int y, int w, int h, int thick)
{
    bars_stretch(&c[0], x, y, w, thick);
    bars_stretch(&c[1], x, y + h - thick, w, thick);
    bars_stretch(&c[2], x, y, thick, h);
    bars_stretch(&c[3], x + w - thick, y, thick, h);
}

Err tv_init(const char **what)
{
    static const char *const words[4] = { "A", "Take", "B", "Close" };
    void *colours;
    s32 size;
    int i, x = TX_X0;

    *what = "m1/tools.icons";
    icons = (const unsigned char *)LoadFile("m1/tools.icons", &size,
                                            MEMTYPE_CEL);
    if (icons == NULL || size != TOOL_ART_BYTES)
        return -1;
    *what = "m1/tools.plut";
    colours = LoadFile("m1/tools.plut", &size, MEMTYPE_CEL);
    if (colours == NULL || size != 64)
        return -1;
    *what = "";
    for (i = 0; i < 4; i++) {
        bars_plain(&shade[i], panel);
        shade[i].ccb_PIXC = (u32)HALF << 16 | HALF;
        bars_plain(&back[1 + i], edge);
        bars_plain(&chosen[i], yellow);
    }
    bars_stretch(&shade[0], 0, 0, 320, Y);
    bars_stretch(&shade[1], 0, Y + H, 320, 240 - Y - H);
    bars_stretch(&shade[2], 0, Y, X, H);
    bars_stretch(&shade[3], X + W, Y, 320 - X - W, H);
    bars_plain(&back[0], panel);
    bars_stretch(&back[0], X, Y, W, H);
    sides(&back[1], X, Y, W, H, LINE);
    for (i = 0; i < TOOLS; i++) {
        CCB *c = &icon[i];
        int w = tool_art[i].w, h = tool_art[i].h;

        /* The first one drawn loads the colours for all. */
        c->ccb_Flags = ICON_FLAGS | (i == tool_order[0] ? CCB_LDPLUT : 0);
        c->ccb_PLUTPtr = colours;
        c->ccb_XPos = (Coord)(tool_art[i].x * 65536L);
        c->ccb_YPos = (Coord)(tool_art[i].y * 65536L);
        c->ccb_HDX = 1 << 20;
        c->ccb_VDY = 1 << 16;
        c->ccb_PIXC = 0x1F001F00;
        c->ccb_PRE0 = PRE0_BPP_8 | ((h - PRE0_VCNT_PREFETCH) << PRE0_VCNT_SHIFT);
        c->ccb_PRE1 = PRE1_TLLSB_PDC0 |
                      (((w + 3) / 4 - PRE1_WOFFSET_PREFETCH) <<
                       PRE1_WOFFSET10_SHIFT) |
                      ((w - PRE1_TLHPCNT_PREFETCH) << PRE1_TLHPCNT_SHIFT);
        c->ccb_Width = w;
        c->ccb_Height = h;
    }
    text_place(&name_text, TX_X0, TEXT_Y, TX_LEFT, TX_WHITE);
    text_place(&price_text, TX_X1, TEXT_Y, TX_RIGHT, TX_YELLOW);
    /* mockups.py's keys: a button in black on grey, and what it does. */
    for (i = 0; i < 4; i += 2) {
        int w;

        text_place(&key_text[i], x + 3, KEYS_Y, TX_LEFT, TX_BLACK);
        text_write(&key_text[i], words[i]);
        w = text_width(&key_text[i]) + 6;
        bars_plain(&key[i / 2], grey);
        bars_stretch(&key[i / 2], x, KEYS_Y - 2, w, 12);
        x += w + 4;
        text_place(&key_text[i + 1], x, KEYS_Y, TX_LEFT, TX_GREY);
        text_write(&key_text[i + 1], words[i + 1]);
        x += text_width(&key_text[i + 1]) + 10;
    }
    return 0;
}

void tv_draw(Item bitmap, int whole, int tool, const char *name,
             const char *price)
{
    int i, w = tool_art[tool].w, h = tool_art[tool].h;

    last = NULL;
    text_write(&name_text, name);
    text_write(&price_text, price);
    sides(chosen, tool_art[tool].x - AROUND, tool_art[tool].y - AROUND,
          w + 2 * AROUND, h + 2 * AROUND, LINE);
    for (i = 0; i < 4 && whole; i++)
        add(&shade[i]);
    for (i = 0; i < 5; i++)
        add(&back[i]);
    for (i = 0; i < TOOLS; i++) {
        int n = tool_order[i];
        long size = (tool_art[n].w + 3L) / 4 * 4 * tool_art[n].h;

        icon[n].ccb_SourcePtr = (CelData *)(icons + tool_art[n].at +
                                            (n == tool ? size : 0));
        add(&icon[n]);
    }
    for (i = 0; i < 4; i++)
        add(&chosen[i]);
    add(&name_text.cel);
    add(&price_text.cel);
    for (i = 0; i < 2; i++)
        add(&key[i]);
    for (i = 0; i < 4; i++)
        add(&key_text[i].cel);
    last->ccb_Flags |= CCB_LAST;
    last->ccb_NextPtr = NULL;
    DrawCels(bitmap, whole ? &shade[0] : &back[0]);
}

int tv_beside(int tool, int by)
{
    int row = (tool_art[tool].row + by + ROWS) % ROWS;
    int x = 2 * tool_art[tool].x + tool_art[tool].w;
    int i, best = tool, best_by = 9999;

    for (i = 0; i < TOOLS; i++) {
        int d = 2 * tool_art[i].x + tool_art[i].w - x;

        if (d < 0)
            d = -d;
        if (tool_art[i].row == row && d < best_by) {
            best_by = d;
            best = i;
        }
    }
    return best;
}
