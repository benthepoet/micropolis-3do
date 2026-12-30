/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The chalk's strokes (chalk.h). Plain C89.
 */
#include "chalk.h"

#include "string.h"

#define W 120
#define H 100

void chalk_clear(Chalk *c)
{
    c->nstrokes = 0;
    memset(c->at, 0, sizeof c->at);
}

/* The way that a kind goes. */
static void way(int kind, int *dx, int *dy)
{
    *dx = kind == CK_DOWN || kind == CK_DOT ? 0 : kind == CK_LEFT_DOWN ? -1 : 1;
    *dy = kind == CK_RIGHT || kind == CK_DOT ? 0 : 1;
}

int chalk_step(int x0, int y0, int x1, int y1, int *x, int *y)
{
    /* From the upper end, or the left one. */
    int turn = y1 < y0 || (y1 == y0 && x1 < x0);

    *x = turn ? x1 : x0;
    *y = turn ? y1 : y0;
    if (y0 == y1)
        return CK_RIGHT;
    if (x0 == x1)
        return CK_DOWN;
    return (x1 > x0) == (y1 > y0) ? CK_RIGHT_DOWN : CK_LEFT_DOWN;
}

static int append(Chalk *c, unsigned long stroke)
{
    int n = c->nstrokes;

    if (n == CK_STROKES)
        return 0;
    c->strokes[n] = stroke;
    c->nstrokes = n + 1;
    return 1;
}

/* The stroke that begins at a tile with a step of this kind, if one does. */
static void begin(Chalk *c, int x, int y, int kind)
{
    const unsigned char *at = c->at + x * H + y;
    int dx, dy, by, n = 0;

    way(kind, &dx, &dy);
    by = dx * H + dy;
    if (by != 0) {
        /* A step ends on the map, so what is after one always is. */
        if (x - dx >= 0 && x - dx < W && y - dy >= 0 && (at[-by] & kind))
            return;
        for (n = 1; at[n * by] & kind; n++)
            ;
    }
    append(c, CK_STROKE(x, y, kind, n));
}

void chalk_list(Chalk *c)
{
    const unsigned char *at = c->at;
    int x, y, kind;

    c->nstrokes = 0;
    for (x = 0; x < W; x++, at += H)
        for (y = 0; y < H; y++) {
            /* Most tiles have none, so 4 at a time. */
            if (y % 4 == 0 && *(const unsigned long *)(at + y) == 0) {
                y += 3;
                continue;
            }
            if (at[y] == 0)
                continue;
            for (kind = CK_RIGHT; kind <= CK_DOT; kind <<= 1)
                if (at[y] & kind)
                    begin(c, x, y, kind);
        }
}

int chalk_add(Chalk *c, int x, int y, int kind, int over)
{
    unsigned char *at = c->at + x * H + y;
    int n = c->nstrokes, dx, dy;

    if (over) {
        unsigned long s = c->strokes[n - 1];

        c->at[CK_X(s) * H + CK_Y(s)] &= ~CK_DOT;
    }
    if (*at & kind) {
        if (over)
            c->nstrokes = n - 1;
        return 1;
    }
    *at |= kind;
    if (over) {
        c->strokes[n - 1] = CK_STROKE(x, y, kind, 1);
        return 1;
    }
    way(kind, &dx, &dy);
    if (n > 0 && kind != CK_DOT && CK_KIND(c->strokes[n - 1]) == kind) {
        unsigned long s = c->strokes[n - 1];
        int steps = CK_STEPS(s);

        if (x == CK_X(s) + dx * steps && y == CK_Y(s) + dy * steps) {
            c->strokes[n - 1] = s + 1;
            return 1;
        }
        if (x + dx == CK_X(s) && y + dy == CK_Y(s)) {
            c->strokes[n - 1] = CK_STROKE(x, y, kind, steps + 1);
            return 1;
        }
    }
    return append(c, CK_STROKE(x, y, kind, kind != CK_DOT));
}
