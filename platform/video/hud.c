/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 3DO HUD (hud.h).
 *
 * Each text is a small cel of its own (text.h): together about 5,000 pixels a
 * picture.
 */
#include "hud.h"
#include "bars.h"
#include "text.h"

#include "string.h"
#include "stdio.h"

/* mockups.py's */
#define EDGE 0x2DB4
#define FIELD 0x0444
#define GREEN 0x338E
#define BLUE 0x429F
#define CENTRE ((TX_X0 + TX_X1) / 2)

#define FLAGS (CCB_NPABS | CCB_SPABS | CCB_PPABS | CCB_LDSIZE | \
               CCB_LDPRS | CCB_LDPPMP | CCB_LDPLUT | CCB_CCBPRE | \
               CCB_YOXY | CCB_ACW | CCB_ACCW | CCB_ACE | CCB_USEAV | CCB_NOBLK)

enum { DATE, FUNDS, NAME, TAX, LEFT, MIDDLE, RIGHT, TEXTS };

static const struct { int x, y, side, colour; } places[TEXTS] = {
    { TX_X0, 12, TX_LEFT, TX_WHITE },
    { TX_X0, 23, TX_LEFT, TX_YELLOW },
    { 150, 12, TX_LEFT, TX_WHITE },
    { 150, 23, TX_LEFT, TX_GREY },
    { TX_X0, 214, TX_LEFT, TX_WHITE },
    { CENTRE, 214, TX_MIDDLE, TX_YELLOW },
    { TX_X1, 214, TX_RIGHT, TX_YELLOW }
};
static Text texts[TEXTS];

/* The demand gauge: 3 letters and bars. 4 bits a pixel. */
#define G_X 240
#define G_Y 13
#define G_W 64
#define G_H 19
static u32 gauge[G_H * G_W / 8];
static u32 gauge_colours[8] = {
    GREEN, (u32)BLUE << 16 | TX_YELLOW, (u32)FIELD << 16 | TX_WHITE, 0, 0, 0, 0, 0
};
#define C_FIELD 4                    /* 1 to 3: R, C and I's */
#define C_WHITE 5
static CCB gauge_cel, lines[2];
static u32 edge[2] = { (u32)EDGE << 16, 0 };

static HudShown last;                /* what the texts say */
static int written;                  /* 0 before the first time */

static void set_cel(CCB *c, void *source, void *colours)
{
    c->ccb_Flags = FLAGS;
    c->ccb_SourcePtr = (CelData *)source;
    c->ccb_PLUTPtr = colours;
    c->ccb_HDX = 1 << 20;
    c->ccb_HDY = c->ccb_VDX = c->ccb_HDDX = c->ccb_HDDY = 0;
    c->ccb_VDY = 1 << 16;
    c->ccb_PIXC = 0x1F001F00;
}

void hud_init(void)
{
    int i;

    for (i = 0; i < TEXTS; i++)
        text_place(&texts[i], places[i].x, places[i].y, places[i].side,
                   places[i].colour);
    set_cel(&gauge_cel, gauge, gauge_colours);
    gauge_cel.ccb_XPos = (Coord)(G_X * 65536L);
    gauge_cel.ccb_YPos = (Coord)(G_Y * 65536L);
    gauge_cel.ccb_PRE0 = PRE0_BPP_4 |
                         ((G_H - PRE0_VCNT_PREFETCH) << PRE0_VCNT_SHIFT);
    gauge_cel.ccb_PRE1 = PRE1_TLLSB_PDC0 |
                         ((G_W / 8 - PRE1_WOFFSET_PREFETCH) <<
                          PRE1_WOFFSET8_SHIFT) |
                         ((G_W - PRE1_TLHPCNT_PREFETCH) << PRE1_TLHPCNT_SHIFT);
    gauge_cel.ccb_Width = G_W;
    gauge_cel.ccb_Height = G_H;
    for (i = 0; i < 2; i++) {
        bars_plain(&lines[i], edge);
        bars_stretch(&lines[i], 0, i ? BARS_BOTTOM - BARS_LINE : BARS_TOP, 320,
                     BARS_LINE);
    }
}

/* n with commas. A debt is -$382, not the original's $-,382 (BUG-005; the owner
 * chose that). */
static void money(char *to, const char *before, long n)
{
    char digits[16];
    int len, i;

    sprintf(digits, "%ld", n < 0 ? -n : n);
    len = (int)strlen(digits);
    sprintf(to, "%s%s$", before, n < 0 ? "-" : "");
    to += strlen(to);
    for (i = 0; i < len; i++) {
        if (i > 0 && (len - i) % 3 == 0)
            *to++ = ',';
        *to++ = digits[i];
    }
    *to = 0;
}

static void block(int x, int y, int w, int h, int colour)
{
    int i, j;

    for (j = y; j < y + h; j++)
        for (i = x; i < x + w; i++) {
            int shift = 28 - i % 8 * 4;
            u32 *p = &gauge[j * (G_W / 8) + i / 8];

            *p = (*p & ~(15UL << shift)) | (u32)colour << shift;
        }
}

/* mockups.py's valves. */
static void draw_gauge(const int *demand)
{
    int i, r, x;

    memset(gauge, 0, sizeof gauge);
    for (i = 0; i < 3; i++) {
        const u32 *g = text_glyph("RCI"[i]);
        int n = demand[i], h = ((n < 0 ? -n : n) * 9 + 14) / 15;

        for (r = 0; r < TX_ROWS; r++)
            for (x = 0; x < (int)g[0]; x++)
                if (g[1 + r] >> (31 - x) & 1)
                    block(i * 20 + x, 5 + r, 1, 1, i + 1);
        block(i * 20 + 9, 0, 6, G_H, C_FIELD);
        if (n > 0)
            block(i * 20 + 9, 9 - h, 6, h, i + 1);
        else if (n < 0)
            block(i * 20 + 9, 10, 6, h, i + 1);
        block(i * 20 + 9, 9, 6, 1, C_WHITE);
    }
}

static void refresh(const HudShown *h)
{
    static const char *const months[12] = {
        "Jan", "Feb", "Mar", "Apr", "May", "Jun",
        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
    };
    char text[48];

    if (!written || h->year != last.year || h->month != last.month) {
        sprintf(text, "%s %d", months[h->month], h->year);
        text_write(&texts[DATE], text);
    }
    if (!written || h->funds != last.funds) {
        money(text, "Funds: ", h->funds);
        text_write(&texts[FUNDS], text);
    }
    if (!written || h->tax != last.tax) {
        sprintf(text, "Tax Rate: %d%%", h->tax);
        text_write(&texts[TAX], text);
    }
    if (!written || h->demand[0] != last.demand[0] ||
        h->demand[1] != last.demand[1] || h->demand[2] != last.demand[2])
        draw_gauge(h->demand);
    text_write(&texts[NAME], h->name);
    text_write(&texts[LEFT], h->left);
    text_write(&texts[MIDDLE], h->middle);
    text_write(&texts[RIGHT], h->right);
    text_colour(&texts[LEFT], h->alarm ? TX_RED : TX_WHITE);
    last = *h;
    written = 1;
}

/* The cel after end. Returns it. */
static CCB *add(CCB **first, CCB *end, CCB *c)
{
    c->ccb_Flags &= ~CCB_LAST;
    c->ccb_NextPtr = NULL;
    if (end == NULL)
        *first = c;
    else
        end->ccb_NextPtr = c;
    return c;
}

CCB *hud_cels(CCB *list, const HudShown *h)
{
    CCB *first = NULL, *end = NULL;
    int i;

    if (!bars_top && !bars_bottom)
        return list;
    refresh(h);
    if (bars_top) {
        end = add(&first, end, &lines[0]);
        end = add(&first, end, &gauge_cel);
    }
    if (bars_bottom)
        end = add(&first, end, &lines[1]);
    for (i = 0; i < TEXTS; i++)
        if ((i < LEFT ? bars_top : bars_bottom) && text_width(&texts[i]) > 0)
            end = add(&first, end, &texts[i].cel);
    end->ccb_Flags |= CCB_LAST;
    return bars_join(list, first);
}
