/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The menu (menu.c) on the PC, with a city that takes its time. Random buttons
 * go down. What was asked for happens up to 40 pictures later, which Opera is
 * too fast to show. Two screens are drawn in turn, and:
 *
 * - once nothing happens for 3 pictures, the one that shows says what is true;
 * - one that is drawn without the map had nothing on it that would stay.
 *
 * Usage: menutest. Exits 1 if anything is wrong.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "menu.h"
#include "event.h"
#include "../video/menuview.h"

const char *const live_disasters[] = { "a", "b", "c", "d", "e", "f" };
const int live_ndisasters = 6;

/* What a screen has: its panels, and its words. */
typedef struct Shows {
    int kind;                        /* 0: none, 1: the lines, 2: a question */
    int pick, n;
    char words[1000];
} Shows;
static Shows screens[2];
static int cur;
static long pictures, alls, asked, lates;

static void bad(const char *what)
{
    printf("menutest: %s, after %ld pictures\n", what, pictures);
    exit(1);
}

static void say(char *to, const MuLine *l, int n)
{
    int i;

    for (i = 0; i < n; i++)
        sprintf(to + strlen(to), "%s %s %d%d,", l[i].text, l[i].value,
                l[i].on, l[i].dim);
}

void mu_lines(Item bitmap, int whole, const MuLine *all, int nall, int pick,
              const MuLine *own, int n, int line)
{
    Shows *s = &screens[bitmap];

    if (!whole && (s->kind != 1 || (s->n != 0 && (s->n != n ||
                                                  s->pick != pick))))
        bad("something else stays on the screen");
    s->kind = 1;
    s->pick = pick;
    s->n = n;
    sprintf(s->words, "%d %d:", pick, line);
    say(s->words, all, nall);
    say(s->words, own, n);
}

void mu_question(Item bitmap, int whole, const char *action, int yes)
{
    Shows *s = &screens[bitmap];

    if (!whole && s->kind != 2)
        bad("something else stays around the question");
    s->kind = 2;
    sprintf(s->words, "%s %d", action, yes);
}

/* The city. */
#define ROOM 64
static struct { int kind, arg; long at; } queue[ROOM];
static int first, count;

static int ask(int kind, int arg)
{
    int i = (first + count) % ROOM;

    if (count == ROOM)
        bad("too much is asked for");
    queue[i].kind = kind;
    queue[i].arg = arg;
    queue[i].at = pictures + rand() % 40;
    count++;
    asked++;
    return 1;
}

static int city(LiveShown *now)
{
    int any = 0;

    while (count > 0 && queue[first].at <= pictures) {
        int arg = queue[first].arg;

        if (queue[first].kind == LIVE_OPTION)
            now->options = (now->options & ~(1 << arg / 2)) |
                           (arg % 2) << arg / 2;
        else if (queue[first].kind == LIVE_PRIORITY)
            now->priority = arg;
        else if (queue[first].kind == LIVE_PAUSE) {
            if (now->lost)
                bad("a lost game is asked to go on");
            now->stopped = arg;
        } else if (now->lost)
            bad("a lost game is asked for a disaster");
        first = (first + 1) % ROOM;
        count--;
        any = 1;
    }
    return any;
}

int main(void)
{
    static const u32 buttons[] = {
        ControlUp, ControlDown, ControlLeft, ControlRight, ControlA, ControlA,
        ControlA, ControlB, ControlC
    };
    static LiveShown now;
    static Shows want;
    int games;

    srand(109);
    for (games = 0; games < 3000; games++) {
        int steps, quiet = 0;

        memset(&now, 0, sizeof now);
        now.options = rand() % 256;
        now.priority = rand() % 5;
        now.lost = now.stopped = rand() % 4 == 0;
        now.nsprites = rand() % 4;
        for (steps = 0; steps < now.nsprites; steps++)
            now.sprites[steps].type = 1 + rand() % 8;
        memset(screens, 0, sizeof screens);
        first = count = 0;
        mn_open(&now);
        for (steps = 0; steps < 200; steps++) {
            u32 pressed = rand() % 4 == 0 ? buttons[rand() % 9] : 0;
            int due;

            pictures++;
            if (city(&now)) {
                lates += quiet > 2;
                quiet = 0;
            }
            if (pressed)
                quiet = 0;
            if (mn_buttons(pressed, &now, ask) != MN_STAY) {
                mn_open(&now);
                quiet = 0;
            }
            due = mn_due(&now);
            if (due != MN_SAME) {
                if (due == MN_ALL) {
                    screens[cur].kind = screens[cur].n = 0;
                    alls++;
                }
                mn_draw(cur, &now, due);
                cur = !cur;
            }
            if (++quiet < 3)
                continue;
            if (due != MN_SAME)
                bad("it is drawn again for nothing");
            /* Both, drawn once more, must be what they were. */
            want = screens[0];
            if (strcmp(want.words, screens[1].words) != 0)
                bad("the two screens differ");
            mn_draw(0, &now, MN_LINES);
            if (strcmp(want.words, screens[0].words) != 0)
                bad("the screen doesn't say what is true");
        }
    }
    if (lates < 1000)
        bad("the city was never late");
    printf("menutest: %ld pictures, %ld of them whole, %ld things asked for, "
           "%ld done after the last button's pictures\n", pictures, alls, asked,
           lates);
    return 0;
}
