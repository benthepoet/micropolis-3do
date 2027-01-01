/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 3DO panels (panels.h).
 */
#include "panels.h"
#include "bars.h"

/* Half of the screen's pixel, and nothing of the cel's. */
#define HALF (PPMPC_1S_CFBD | PPMPC_MS_CCB | PPMPC_MF_4 | PPMPC_SF_8 | \
              PPMPC_2S_0)

static u32 grey[2] = { (u32)TX_GREY << 16, 0 };

CCB *pn_link(CCB *last, CCB *c)
{
    if (last != NULL)
        last->ccb_NextPtr = c;
    c->ccb_Flags &= ~CCB_LAST;
    return c;
}

void pn_frame(CCB *c, int x, int y, int w, int h, int thick)
{
    bars_stretch(&c[0], x, y, w, thick);
    bars_stretch(&c[1], x, y + h - thick, w, thick);
    bars_stretch(&c[2], x, y, thick, h);
    bars_stretch(&c[3], x + w - thick, y, thick, h);
}

void pn_shade(CCB *c, int x, int y, int w, int h)
{
    static u32 any[2];

    bars_plain(c, any);
    bars_stretch(c, x, y, w, h);
    c->ccb_PIXC = (u32)HALF << 16 | HALF;
}

void keys_place(Keys *k, int y, const char *const *words, int n)
{
    int i, x = TX_X0;

    k->n = n;
    for (i = 0; i < n; i++) {
        Text *button = &k->text[2 * i], *what = button + 1;
        int w;

        text_place(button, x + 3, y, TX_LEFT, TX_BLACK);
        text_write(button, words[2 * i]);
        w = text_width(button) + 6;
        bars_plain(&k->box[i], grey);
        bars_stretch(&k->box[i], x, y - 2, w, 12);
        x += w + 4;
        text_place(what, x, y, TX_LEFT, TX_GREY);
        text_write(what, words[2 * i + 1]);
        x += text_width(what) + 10;
    }
}

CCB *keys_add(Keys *k, CCB *last)
{
    int i;

    for (i = 0; i < k->n; i++)
        last = pn_link(last, &k->box[i]);
    for (i = 0; i < 2 * k->n; i++)
        last = pn_link(last, &k->text[i].cel);
    return last;
}
