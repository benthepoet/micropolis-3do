/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README.
 *
 * The state hash of the ported core, checksum format 1.
 * tests/STATE_MANIFEST defines it. What it covers, and in which order, is
 * statelist.h, which tools/fmap/manifest.py writes from the manifest for
 * the reference's hash (ref/patches/headless/statehash.c) and this one. */
#include <stdio.h>
#include <string.h>

#include "../../core/sim.h"
#include "../game/game.h"
#include "statehash.h"

/* core/rand.c's `next`: the Makefile gives it this name, as the
 * reference's has. */
extern unsigned QUAD ref_rand_next;

typedef char long_is_32_bits[sizeof(long) == 4 ? 1 : -1];

static unsigned long hash;
static FILE *out;
static const char *prefix = "";

static void
word(unsigned long w)
{
    hash = ((hash << 5) | (hash >> 27)) ^ w;
    hash += hash << 3;
    hash += hash << 10;
}

/* Words that memory holds as they are hashed. */
static void
words(const unsigned long *p, long n)
{
    unsigned long h = hash;

    for (; n > 0; n--) {
        h = ((h << 5) | (h >> 27)) ^ *p++;
        h += h << 3;
        h += h << 10;
    }
    hash = h;
}

static void
show(const char *name, long i, long j, long v)
{
    if (out == NULL)
        return;
    fprintf(out, "%s%s", prefix, name);
    if (i >= 0)
        fprintf(out, "[%ld]", i);
    if (j >= 0)
        fprintf(out, "[%ld]", j);
    fprintf(out, " %ld\n", v);
}

static void
value(const char *name, long v)
{
    word((unsigned long)v);
    show(name, -1, -1, v);
}

static long
float_bits(float f)
{
    long bits;

    memcpy(&bits, &f, 4);
    return bits;
}

/* Where a sprite is in the list, from 1. 0 is none. */
static long
place(const SimSprite *sprite)
{
    const SimSprite *s;
    long n = 1;

    if (sprite == NULL)
        return 0;
    for (s = sim->sprite; s != NULL; s = s->next, n++)
        if (s == sprite)
            return n;
    GameFatal("state hash: a sprite pointer isn't in the sprite list");
    return 0;
}

static int
big_endian(void)
{
    static const long one = 1;

    return *(const char *)&one == 0;
}

/* An array, packed into words: nr rows of nc values of size bytes. two
 * says that it has two indices. Every array the core has is one block, so
 * the rows follow each other. */
static void
array(const char *name, const void *data, int two, long nr, long nc, int size)
{
    const unsigned char *bytes = (const unsigned char *)data;
    unsigned long w = 0;
    long n = nr * nc, k = 0, v;
    int bits = 0;

    /* The manifest's shortcut: on a big-endian machine the whole words of
     * an aligned array are its memory. */
    if (out == NULL && big_endian() && ((unsigned long)bytes & 3) == 0) {
        words((const unsigned long *)data, n * size / 4);
        k = n * size / 4 * 4 / size;
    }
    for (; k < n; k++) {
        if (size == 1) {
            v = bytes[k];
            w = (w << 8) | (unsigned long)v;
        } else if (size == 2) {
            v = ((const short *)data)[k];
            w = (w << 16) | ((unsigned long)v & 0xffffUL);
        } else {
            v = ((const int *)data)[k];
            w = (unsigned long)v;
        }
        bits += 8 * size;
        if (bits == 32) {
            word(w);
            w = 0;
            bits = 0;
        }
        show(name, two ? k / nc : k, two ? k % nc : -1L, v);
    }
    if (bits != 0)
        word(w << (32 - bits));
}

/* A map of pointers to columns, which initMapArrays gives one block. */
static const void *
block(const char *name, const void *first, const void *last, long step)
{
    if ((const char *)last != (const char *)first + step)
        GameFatal(name);
    return first;
}

#define SIZE_u8 1
#define SIZE_s16 2
#define SIZE_s32 4
#define SIZE_f32 4
#define SIZE_place 4
#define CHECK(t, x) \
    { typedef char wrong_size[sizeof(x) == SIZE_##t ? 1 : -1]; \
      (void)sizeof(wrong_size); }
#define LONG_s16(x) ((long)(x))
#define LONG_s32(x) ((long)(x))
#define LONG_u8(x) ((long)(unsigned char)(x))
#define LONG_f32(x) float_bits(x)
#define ARRAY_u8(n, a) array(#n, n, 0, 1L, (long)(a), 1);
#define ARRAY_s16(n, a) array(#n, n, 0, 1L, (long)(a), 2);
#define ARRAY_s32(n, a) array(#n, n, 0, 1L, (long)(a), 4);
#define ARRAY_place(n, a) \
    for (i = 0; i < (a); i++) { \
        long v = place((n)[i]); \
        word((unsigned long)v); \
        show(#n, (long)i, -1L, v); \
    }

static void
hash_globals(void)
{
    int i;

#define ST_VAL(t, n) CHECK(t, n) value(#n, LONG_##t(n));
#define ST_ARR(t, n, a) CHECK(t, (n)[0]) ARRAY_##t(n, a)
#define ST_ARR2(t, n, a, b) \
    CHECK(t, (n)[0][0]) \
    array(#n, block(#n, (n)[0], (n)[(a) - 1], \
                    ((a) - 1L) * (b) * SIZE_##t), \
          1, (long)(a), (long)(b), SIZE_##t);
#include "../../ref/patches/headless/statelist.h"
}

static void
hash_sprite(const SimSprite *s)
{
#define ST_SPRITE(t, f) CHECK(t, s->f) value(#f, LONG_##t(s->f));
#include "../../ref/patches/headless/statelist.h"
}

static void
hash_view(const SimView *v)
{
#define ST_VIEW(t, f) CHECK(t, v->f) value(#f, LONG_##t(v->f));
#include "../../ref/patches/headless/statelist.h"
}

unsigned long
state_hash(void)
{
    const SimSprite *s;
    char name[32];
    long n = 0;

    if (sim->editor == NULL || sim->editor->next != NULL ||
        sim->map == NULL || sim->map->next != NULL)
        GameFatal("state hash: needs one editor view and one map view");
    hash = 2166136261UL;
    hash_globals();
    for (s = sim->sprite; s != NULL; s = s->next)
        n++;
    value("sprites", n);
    n = 0;
    for (s = sim->sprite; s != NULL; s = s->next) {
        if (out != NULL)
            sprintf(name, "sprite[%ld].", n++);
        prefix = out != NULL ? name : "";
        hash_sprite(s);
    }
    prefix = "editor.";
    hash_view(sim->editor);
    prefix = "map.";
    hash_view(sim->map);
    prefix = "";
    return hash;
}

unsigned long
state_dump(FILE *f)
{
    unsigned long h;

    out = f;
    h = state_hash();
    out = NULL;
    fprintf(f, "# hash %08lx\n", h);
    return h;
}
