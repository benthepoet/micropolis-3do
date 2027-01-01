/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * 3DO menu (menuview.h).
 *
 * The map behind it is made darker by mixing with the screen, which is slow
 * (docs/DRAWING.md). That is done when the menu opens and when something goes
 * from over the map, once for each of the two screens. Otherwise only the panels
 * are drawn again.
 */
#include "menuview.h"
#include "bars.h"
#include "panels.h"
#include "text.h"

/* mockups.py's menu_over and question. */
#define SELECT 0x1D55
#define EDGE 0x2DB4
#define LINE_H 16
#define TOP 24
#define MAIN_X 16
#define MAIN_W 116
#define OWN_X 136
#define OWN_W 150
#define OWN_END 190
#define VALUE_X 278
#define BAR_Y 206
#define KEYS_Y 212
#define ASK_X 46
#define ASK_Y 64
#define ASK_W 220
#define ASK_H 92
#define ASK_LINE 52                  /* the first answer's, in the panel */

static u32 panel[2] = { (u32)BARS_PANEL << 16, 0 };
static u32 edge[2] = { (u32)EDGE << 16, 0 };
static u32 blue[2] = { (u32)SELECT << 16, 0 };
static u32 red[2] = { (u32)TX_RED << 16, 0 };

typedef struct Box {
    CCB back, frame[4], chosen;
} Box;

static CCB shade, bar, title_bar;
static Box boxes[2];                 /* the menu's or question's, and beside */
static Text names[2][MU_LINES], values[MU_LINES];
static Text title, asks[2], answers[2];
static Keys keys;

void mu_init(void)
{
    static const char *const words[6] = {
        "A", "Choose", "C", "Back", "P", "Close"
    };
    int i, j;

    pn_shade(&shade, 0, 0, 320, 240);
    bars_plain(&bar, panel);
    bars_stretch(&bar, 0, BAR_Y, 320, 240 - BAR_Y);
    bars_plain(&title_bar, red);
    bars_stretch(&title_bar, ASK_X + 2, ASK_Y + 2, ASK_W - 4, 15);
    for (i = 0; i < 2; i++) {
        bars_plain(&boxes[i].back, panel);
        bars_plain(&boxes[i].chosen, blue);
        for (j = 0; j < 4; j++)
            bars_plain(&boxes[i].frame[j], edge);
    }
    for (i = 0; i < MU_LINES; i++) {
        text_place(&names[0][i], MAIN_X + 10, TOP + 10 + LINE_H * i, TX_LEFT,
                   TX_WHITE);
        text_place(&names[1][i], OWN_X + 10, 0, TX_LEFT, TX_WHITE);
        text_place(&values[i], VALUE_X, 0, TX_RIGHT, TX_WHITE);
    }
    text_place(&title, ASK_X + 10, ASK_Y + 5, TX_LEFT, TX_BLACK);
    text_write(&title, "Cause a Disaster");
    for (i = 0; i < 2; i++) {
        text_place(&asks[i], ASK_X + 10, ASK_Y + 24 + 11 * i, TX_LEFT,
                   TX_WHITE);
        text_place(&answers[i], ASK_X + 10, ASK_Y + ASK_LINE + 4 + LINE_H * i,
                   TX_LEFT, TX_WHITE);
    }
    text_write(&asks[0], "Oh no! Do you really want to");
    text_write(&answers[0], "No way!");
    text_write(&answers[1], "I guess so.");
    keys_place(&keys, KEYS_Y, words, 3);
}

static CCB *text_add(CCB *last, Text *t)
{
    return text_width(t) > 0 ? pn_link(last, &t->cel) : last;
}

/* A panel, with the line at y chosen in it. */
static CCB *box_add(CCB *last, Box *b, int x, int y, int w, int h, int at)
{
    int i;

    bars_stretch(&b->back, x, y, w, h);
    pn_frame(b->frame, x, y, w, h, 2);
    bars_stretch(&b->chosen, x + 2, at, w - 4, LINE_H);
    last = pn_link(last, &b->back);
    for (i = 0; i < 4; i++)
        last = pn_link(last, &b->frame[i]);
    return pn_link(last, &b->chosen);
}

static void draw(Item bitmap, int whole, CCB *first, CCB *last)
{
    if (whole) {
        last = keys_add(&keys, pn_link(last, &bar));
        shade.ccb_Flags &= ~CCB_LAST;
        shade.ccb_NextPtr = first;
        first = &shade;
    }
    last->ccb_Flags |= CCB_LAST;
    last->ccb_NextPtr = NULL;
    DrawCels(bitmap, first);
}

void mu_lines(Item bitmap, int whole, const MuLine *all, int nall, int pick,
              const MuLine *own, int n, int line)
{
    CCB *last;
    int i, y = TOP + LINE_H * pick;

    last = box_add(NULL, &boxes[0], MAIN_X, TOP, MAIN_W, 14 + LINE_H * nall,
                   y + 6);
    for (i = 0; i < nall; i++) {
        text_colour(&names[0][i], all[i].dim ? TX_DIM : TX_WHITE);
        text_write(&names[0][i], all[i].text);
        last = text_add(last, &names[0][i]);
    }
    if (n > 0) {
        if (y > OWN_END - LINE_H * n)
            y = OWN_END - LINE_H * n;
        if (y < TOP)
            y = TOP;
        last = box_add(last, &boxes[1], OWN_X, y, OWN_W, 14 + LINE_H * n,
                       y + 6 + LINE_H * line);
        for (i = 0; i < n; i++) {
            Text *name = &names[1][i], *value = &values[i];

            name->cel.ccb_YPos = value->cel.ccb_YPos =
                (Coord)((y + 10 + LINE_H * i) * 65536L);
            text_colour(name, own[i].dim ? TX_DIM : TX_WHITE);
            text_colour(value, own[i].on ? TX_GREEN : TX_DIM);
            text_write(name, own[i].text);
            text_write(value, own[i].value);
            last = text_add(text_add(last, name), value);
        }
    }
    draw(bitmap, whole, &boxes[0].back, last);
}

void mu_question(Item bitmap, int whole, const char *action, int yes)
{
    CCB *last;
    int i;

    text_write(&asks[1], action);
    last = box_add(NULL, &boxes[0], ASK_X, ASK_Y, ASK_W, ASK_H,
                   ASK_Y + ASK_LINE + LINE_H * yes);
    last = text_add(pn_link(last, &title_bar), &title);
    for (i = 0; i < 2; i++)
        last = text_add(text_add(last, &asks[i]), &answers[i]);
    draw(bitmap, whole, &boxes[0].back, last);
}
