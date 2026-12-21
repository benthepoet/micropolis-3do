/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The comparison engine. build.py writes the tables it reads. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "compare.h"

/* The program is built -m32: an address is four bytes. */
typedef char check_address[sizeof(void *) == 4 &&
                           sizeof(long) == 4 ? 1 : -1];

typedef struct {
    const char *name;
    unsigned char *port;        /* null: the port has no such global */
    unsigned char *ref;
    unsigned long size;
    int pointers;               /* it holds addresses (pointers.txt): 1,
                                   or 2 for addresses of constant text */
} CmpGlobal;

/* How often the cases called a ported function and its original. */
typedef struct {
    const char *name;
    unsigned long *port;
    unsigned long *ref;
} CmpFunction;

/* An address inside every allocated block of `size` bytes (pointers.txt).
 * An array's place is EVERY: each whole word of the block is one. */
typedef struct {
    const char *name;
    unsigned long size;
    unsigned long place;
} CmpAddress;

#define EVERY 0xffffffffUL

/* The first and last place of the addresses that p gives a block. */
static unsigned long
last_place(const CmpAddress *p)
{
    return p->place == EVERY ? (p->size & ~3UL) - 4 : p->place;
}

static unsigned long
first_place(const CmpAddress *p)
{
    return p->place == EVERY ? 0 : p->place;
}

extern const CmpGlobal cmp_globals[];
extern const CmpAddress cmp_addresses[];
extern const CmpFunction cmp_functions[];
extern const CmpCase *const cmp_cases[];

/* The memory each side allocates. Both areas fill in the same order, so
 * the same call gives the same offset. Nothing is ever reused. */
#define AREA 0x400000UL
#define GAP 64UL                /* unused bytes after each block */
#define BLOCKS 4096

typedef struct {
    const char *side;
    unsigned char *memory;
    unsigned long used;
    int blocks;
    unsigned long start[BLOCKS], size[BLOCKS];
    int freed[BLOCKS];
} Heap;

static double ref_memory[AREA / sizeof(double)];
static double port_memory[AREA / sizeof(double)];
static Heap ref_heap, port_heap;

/* The UI calls each side made since the last cmp_sync: their texts, one
 * after another, each with its ending zero. */
#define UI_BYTES 0x100000UL

typedef struct {
    const char *side;
    unsigned long used;
    unsigned long calls;
    char text[UI_BYTES];
} UiLog;

static UiLog ref_ui, port_ui;
static unsigned long ui_compared;
static unsigned long port_ran;  /* port_calls() when the logs were cleared */

static unsigned char **initial; /* the original's globals at the start */
static unsigned char **port_initial;
static unsigned char **before;  /* the original's globals at cmp_sync */
static const char *current;
static int synced;
static unsigned long checks;
static unsigned long seed = 2463534242UL;

unsigned long
cmp_random(void)
{
    seed ^= seed << 13 & 0xffffffffUL;
    seed ^= seed >> 17;
    seed ^= seed << 5 & 0xffffffffUL;
    return seed;
}

static void
fail(void)
{
    printf("compare: FAIL\n");
    exit(1);
}

static void *
allocate(Heap *h, unsigned long size, int fill)
{
    unsigned char *p = h->memory + h->used;

    if (h->blocks == BLOCKS || size > AREA || h->used + size + GAP > AREA) {
        printf("%s: the %s's memory area is full\n", current, h->side);
        fail();
    }
    memset(p, fill, size);
    h->start[h->blocks] = h->used;
    h->size[h->blocks] = size;
    h->blocks++;
    h->used = (h->used + size + GAP + 15) & ~15UL;
    return p;
}

static void
release(Heap *h, void *p)
{
    int i;

    if (!p)
        return;
    for (i = 0; i < h->blocks; i++)
        if (h->memory + h->start[i] == (unsigned char *)p && !h->freed[i]) {
            h->freed[i] = 1;
            return;
        }
    printf("%s: the %s frees memory it didn't allocate\n", current, h->side);
    fail();
}

/* What the two sides call instead of the C library (build.py). malloc's
 * memory holds a pattern, so that using it unset shows. */
void *cmp_ref_malloc(unsigned int n) { return allocate(&ref_heap, n, 0xa5); }
void *cmp_port_malloc(unsigned int n) { return allocate(&port_heap, n, 0xa5); }
void *cmp_ref_calloc(unsigned int n, unsigned int size)
{
    return allocate(&ref_heap, (unsigned long)n * size, 0);
}
void *cmp_port_calloc(unsigned int n, unsigned int size)
{
    return allocate(&port_heap, (unsigned long)n * size, 0);
}
void cmp_ref_free(void *p) { release(&ref_heap, p); }
void cmp_port_free(void *p) { release(&port_heap, p); }

static void
log_ui(UiLog *u, const char *text)
{
    unsigned long n = strlen(text) + 1;

    if (n > UI_BYTES - u->used) {
        printf("%s: the %s's UI call log is full\n", current, u->side);
        fail();
    }
    memcpy(u->text + u->used, text, n);
    u->used += n;
    u->calls++;
}

void
cmp_ui(const char *text)
{
    log_ui(&port_ui, text);
}

/* What the original's Eval calls instead of Tcl (build.py). 0 is TCL_OK. */
int
cmp_ref_Tcl_Eval(void *interp, char *text, int flags, char **end)
{
    (void)interp;
    (void)flags;
    (void)end;
    log_ui(&ref_ui, text);
    cmp_ui_effect(text);
    return 0;
}

/* How often the cases have called any ported function. */
static unsigned long
port_calls(void)
{
    unsigned long n = 0;
    int f;

    for (f = 0; cmp_functions[f].name; f++)
        n += *cmp_functions[f].port;
    return n;
}

static void
clear_ui(void)
{
    port_ran = port_calls();
    ref_ui.used = ref_ui.calls = 0;
    port_ui.used = port_ui.calls = 0;
}

/* Both sides made the same UI calls in the same order. */
static int
compare_ui(const char *what, long a, long b)
{
    const char *p = ref_ui.text, *q = port_ui.text;
    unsigned long i;

    for (i = 0; i < ref_ui.calls || i < port_ui.calls; i++) {
        if (i >= ref_ui.calls)
            p = "(none)";
        if (i >= port_ui.calls)
            q = "(none)";
        if (i >= ref_ui.calls || i >= port_ui.calls || strcmp(p, q) != 0) {
            printf("%s, %s (%ld, %ld): UI call %lu differs: original %s, "
                   "port %s\n", current, what, a, b, i + 1, p, q);
            return 1;
        }
        p += strlen(p) + 1;
        q += strlen(q) + 1;
    }
    ui_compared += ref_ui.calls;
    return 0;
}

/* UI calls that no cmp_check has compared. If the case has called no
 * ported function since the logs were cleared, the original made them
 * alone, to set up. */
static void
end_ui(const char *what)
{
    if ((synced || port_ui.calls || port_calls() != port_ran) &&
        compare_ui(what, 0, 0))
        fail();
    clear_ui();
}

/* The port's address for the original's, or the same address if it is
 * null or not one the engine knows; *known says which. */
static unsigned long
translate(unsigned long p, int *known)
{
    const CmpGlobal *g;
    unsigned long from = (unsigned long)ref_heap.memory;

    *known = 1;
    if (p == 0)
        return 0;
    if (p >= from && p < from + ref_heap.used)
        return p - from + (unsigned long)port_heap.memory;
    for (g = cmp_globals; g->name; g++) {
        from = (unsigned long)g->ref;
        if (g->port && p >= from && p < from + g->size)
            return p - from + (unsigned long)g->port;
    }
    *known = 0;
    return p;
}

void
cmp_pointer(const char *what, long a, long b, const void *ref,
            const void *port)
{
    int known;
    unsigned long want = translate((unsigned long)ref, &known);

    checks++;
    if (known && want == (unsigned long)port)
        return;
    printf("%s, %s (%ld, %ld): the returned addresses %s\n", current, what,
           a, b, known ? "are different places" : "can't be compared");
    fail();
}

/* An address in a global that pointers.txt doesn't list: each side holds
 * the same place in its own area. A number that only looks like an address
 * is the same number on both sides, so it isn't taken for one. cmp_sync
 * would give the port the original's address, and it would then work on
 * the original's memory unnoticed. */
static int
unlisted(const char *what, long a, long b)
{
    const CmpGlobal *g;
    unsigned long k, p, q;

    for (g = cmp_globals; g->name; g++)
        for (k = 0; g->port && !g->pointers && k + 4 <= g->size; k += 4) {
            memcpy(&p, g->ref + k, 4);
            memcpy(&q, g->port + k, 4);
            p -= (unsigned long)ref_heap.memory;
            q -= (unsigned long)port_heap.memory;
            if (p == q && p < ref_heap.used) {
                printf("%s, %s (%ld, %ld): %s holds an address. Add it to "
                       "pointers.txt\n", current, what, a, b, g->name);
                return 1;
            }
        }
    return 0;
}

/* Both sides allocated and freed the same. */
static int
compare_blocks(const char *what, long a, long b)
{
    int i;

    for (i = 0; i < ref_heap.blocks || i < port_heap.blocks; i++)
        if (i >= ref_heap.blocks || i >= port_heap.blocks ||
            ref_heap.size[i] != port_heap.size[i] ||
            ref_heap.freed[i] != port_heap.freed[i]) {
            printf("%s, %s (%ld, %ld): allocation %d differs: "
                   "original %ld bytes%s, port %ld bytes%s (-1 is none)\n",
                   current, what, a, b, i,
                   i < ref_heap.blocks ? (long)ref_heap.size[i] : -1L,
                   ref_heap.freed[i] ? ", freed" : "",
                   i < port_heap.blocks ? (long)port_heap.size[i] : -1L,
                   port_heap.freed[i] ? ", freed" : "");
            return 1;
        }
    return 0;
}

/* The block that byte k of the area is in, or comes after. */
static int
block_at(unsigned long k)
{
    int i;

    for (i = ref_heap.blocks - 1; ref_heap.start[i] > k; i--)
        ;
    return i;
}

/* Whether pointers.txt says that byte k of the area is part of an address. */
static int
in_address(unsigned long k)
{
    const CmpAddress *p;
    int i = block_at(k);

    for (p = cmp_addresses; p->name; p++)
        if (p->size == ref_heap.size[i] &&
            k - ref_heap.start[i] - first_place(p) <
            last_place(p) - first_place(p) + 4)
            return 1;
    return 0;
}

/* The addresses in allocated memory point to the same places. One that
 * was never set still holds malloc's pattern. */
static int
compare_addresses(const char *what, long a, long b)
{
    const CmpAddress *g;
    unsigned long p, q, place;
    int i, known;

    for (i = 0; i < ref_heap.blocks; i++)
        for (g = cmp_addresses; g->name; g++) {
            if (g->size != ref_heap.size[i])
                continue;
            for (place = first_place(g); place <= last_place(g); place += 4) {
                memcpy(&p, ref_heap.memory + ref_heap.start[i] + place, 4);
                memcpy(&q, port_heap.memory + ref_heap.start[i] + place, 4);
                if (p == 0xa5a5a5a5UL && q == p)
                    continue;
                p = translate(p, &known);
                if (known && p == q)
                    continue;
                printf("%s, %s (%ld, %ld): allocation %d (%s), byte %lu, "
                       "%s\n", current, what, a, b, i, g->name, place, known ?
                       "points to a different place" :
                       "holds an address that can't be compared");
                return 1;
            }
        }
    return 0;
}

/* An address in allocated memory that pointers.txt doesn't list. See
 * unlisted: cmp_sync would give the port the original's address. */
static int
unlisted_in_heap(void)
{
    unsigned long k, p, q;

    for (k = 0; k + 4 <= ref_heap.used; k += 4) {
        memcpy(&p, ref_heap.memory + k, 4);
        memcpy(&q, port_heap.memory + k, 4);
        if (p == q)
            continue;
        p -= (unsigned long)ref_heap.memory;
        q -= (unsigned long)port_heap.memory;
        if (p == q && p < ref_heap.used && !in_address(k)) {
            int i = block_at(k);

            printf("%s, cmp_sync: allocation %d (%lu bytes), byte %lu, holds "
                   "an address. Add the block to pointers.txt\n", current, i,
                   ref_heap.size[i], k - ref_heap.start[i]);
            return 1;
        }
    }
    return 0;
}

/* ... and hold the same there. */
static int
compare_heaps(const char *what, long a, long b)
{
    unsigned long k;
    int i;

    if (compare_blocks(what, a, b) || compare_addresses(what, a, b))
        return 1;
    for (k = 0; k < ref_heap.used; k++)
        if (ref_heap.memory[k] != port_heap.memory[k] && !in_address(k)) {
            i = block_at(k);
            printf("%s, %s (%ld, %ld): allocated memory differs: "
                   "allocation %d (%lu bytes), byte %lu: original %02x, "
                   "port %02x\n", current, what, a, b, i, ref_heap.size[i],
                   k - ref_heap.start[i], ref_heap.memory[k],
                   port_heap.memory[k]);
            return 1;
        }
    return 0;
}

void
cmp_sync(void)
{
    const CmpGlobal *g;
    const CmpAddress *h;
    int i;

    end_ui("cmp_sync");
    if (compare_blocks("cmp_sync", 0, 0) || unlisted("cmp_sync", 0, 0) ||
        unlisted_in_heap())
        fail();
    for (g = cmp_globals, i = 0; g->name; g++, i++) {
        memcpy(before[i], g->ref, g->size);
        if (g->port && !g->pointers)
            memcpy(g->port, g->ref, g->size);
        else if (g->port) {
            unsigned long k, p;
            int known;

            for (k = 0; k < g->size; k += 4) {
                memcpy(&p, g->ref + k, 4);
                p = translate(p, &known);
                /* The port keeps its own constant text (compare_text). */
                if (known || g->pointers != 2)
                    memcpy(g->port + k, &p, 4);
            }
        }
    }
    memcpy(port_heap.memory, ref_heap.memory, ref_heap.used);
    for (i = 0; i < ref_heap.blocks; i++)
        for (h = cmp_addresses; h->name; h++)
            if (h->size == ref_heap.size[i]) {
                unsigned long p, place;
                int known;

                for (place = first_place(h); place <= last_place(h);
                     place += 4) {
                    unsigned char *at = port_heap.memory +
                                        ref_heap.start[i] + place;

                    memcpy(&p, at, 4);
                    p = translate(p, &known);
                    memcpy(at, &p, 4);
                }
            }
    synced = 1;
}

/* Whether an address of the port's is in its allocated memory or globals. */
static int
in_port(unsigned long p)
{
    const CmpGlobal *g;

    if (p - (unsigned long)port_heap.memory < port_heap.used)
        return 1;
    for (g = cmp_globals; g->name; g++)
        if (g->port && p - (unsigned long)g->port < g->size)
            return 1;
    return 0;
}

/* A global of addresses of text: each word null on both sides, at the same
 * place in allocated memory, or pointing to the same constant text. Each
 * side has its own copy of constant text, so those addresses differ. */
static int
compare_text(const CmpGlobal *g, const char *what, long a, long b)
{
    unsigned long k;

    for (k = 0; k + 4 <= g->size; k += 4) {
        const char *p, *q;
        unsigned long want;
        int known;

        memcpy(&p, g->ref + k, 4);
        memcpy(&q, g->port + k, 4);
        want = translate((unsigned long)p, &known);
        if (known ? want == (unsigned long)q :
            q && !in_port((unsigned long)q) && strcmp(p, q) == 0)
            continue;
        printf("%s, %s (%ld, %ld): %s[%lu] %s\n", current, what, a, b,
               g->name, k / 4, !p || !q ? "is null on one side only" :
               known || in_port((unsigned long)q) ?
               "points to a different place" : "is different text");
        return 1;
    }
    return 0;
}

/* Every global of the port against the original's. With `watch`, also
 * the original's other globals against their values at cmp_sync. */
static void
compare_globals(const char *what, long a, long b, int watch)
{
    const CmpGlobal *g;
    unsigned long k;
    int i, bad = 0;

    if (unlisted(what, a, b))
        fail();
    for (g = cmp_globals, i = 0; g->name; g++, i++) {
        const unsigned char *want = g->ref;
        const unsigned char *got = g->port ? g->port : before[i];

        if (g->port && g->pointers == 2) {
            if (compare_text(g, what, a, b))
                bad = 1;
            continue;
        }
        if (g->port && g->pointers) {
            for (k = 0; k < g->size; k += 4) {
                unsigned long p, q;
                int known;

                memcpy(&p, g->ref + k, 4);
                memcpy(&q, g->port + k, 4);
                p = translate(p, &known);
                if (known && p == q)
                    continue;
                printf("%s, %s (%ld, %ld): %s[%lu] %s\n", current, what, a,
                       b, g->name, k / 4, known ?
                       "points to a different place" :
                       "holds an address that can't be compared");
                bad = 1;
                break;
            }
            continue;
        }
        if ((!g->port && !watch) || memcmp(want, got, g->size) == 0)
            continue;
        for (k = 0; want[k] == got[k]; k++)
            ;
        printf("%s, %s (%ld, %ld): %s differs at byte %lu: "
               "original %02x, port %02x%s\n", current, what, a, b, g->name,
               k, want[k], got[k],
               g->port ? "" : " (the port has no such global)");
        bad = 1;
    }
    if (compare_heaps(what, a, b))
        bad = 1;
    if (bad)
        fail();
}

void
cmp_check(const char *what, long a, long b)
{
    int bad;

    if (!synced) {
        printf("%s: cmp_check without cmp_sync\n", current);
        fail();
    }
    synced = 0;
    checks++;
    bad = compare_ui(what, a, b);
    clear_ui();
    compare_globals(what, a, b, 1);
    if (bad)
        fail();
}

void
cmp_result(const char *what, long a, long b, long ref, long port)
{
    checks++;
    if (ref == port)
        return;
    printf("%s, %s (%ld, %ld): original returns %ld, port %ld\n",
           current, what, a, b, ref, port);
    fail();
}

/* Every case starts with empty memory areas and both sides' starting
 * values, so it gives the same result alone as in a full run. */
static void
restart(Heap *h)
{
    memset(h->memory, 0, h->used);
    memset(h->freed, 0, sizeof h->freed);
    h->used = 0;
    h->blocks = 0;
}

/* Usage: compare [FUNCTION]: every case, or one function's. */
int
main(int argc, char **argv)
{
    const CmpGlobal *g;
    int i, f, n, missing = 0, shared = 0, ran = 0;

    ref_heap.side = "original";
    ref_heap.memory = (unsigned char *)ref_memory;
    port_heap.side = "port";
    ref_ui.side = "original";
    port_ui.side = "port";
    port_heap.memory = (unsigned char *)port_memory;
    for (n = 0; cmp_globals[n].name; n++)
        ;
    before = malloc((n + 1) * sizeof *before);
    initial = malloc((n + 1) * sizeof *initial);
    port_initial = malloc((n + 1) * sizeof *port_initial);
    for (g = cmp_globals, i = 0; g->name; g++, i++) {
        before[i] = malloc(g->size);
        initial[i] = malloc(g->size);
        memcpy(initial[i], g->ref, g->size);
        port_initial[i] = malloc(g->size);
        if (g->port)
            memcpy(port_initial[i], g->port, g->size);
        if (g->port)
            shared++;
    }
    /* Tables and starting values, before cmp_sync copies over them. */
    current = "start";
    compare_globals("initial values", 0, 0, 0);
    /* Every ported function has a case. */
    for (f = 0; cmp_functions[f].name; f++) {
        int found = 0;

        for (i = 0; cmp_cases[i]; i++) {
            const CmpCase *c;

            for (c = cmp_cases[i]; c->function; c++)
                if (strcmp(c->function, cmp_functions[f].name) == 0)
                    found = 1;
        }
        if (!found) {
            printf("%s: ported, but no case tests it\n",
                   cmp_functions[f].name);
            missing = 1;
        }
    }
    if (missing)
        fail();
    for (i = 0; cmp_cases[i]; i++) {
        const CmpCase *c;

        for (c = cmp_cases[i]; c->function; c++) {
            unsigned long start = checks;

            if (argc > 1 && strcmp(argv[1], c->function) != 0)
                continue;
            for (f = 0; cmp_functions[f].name; f++)
                if (strcmp(cmp_functions[f].name, c->function) == 0)
                    break;
            if (!cmp_functions[f].name) {
                printf("%s: has a case, but isn't ported\n", c->function);
                fail();
            }
            *cmp_functions[f].port = *cmp_functions[f].ref = 0;
            restart(&ref_heap);
            restart(&port_heap);
            for (g = cmp_globals, n = 0; g->name; g++, n++) {
                memcpy(g->ref, initial[n], g->size);
                if (g->port)
                    memcpy(g->port, port_initial[n], g->size);
            }
            synced = 0;
            clear_ui();
            ui_compared = 0;
            current = c->function;
            c->run();
            end_ui("end of the case");
            if (*cmp_functions[f].port == 0 ||
                *cmp_functions[f].port != *cmp_functions[f].ref) {
                printf("%s: its case calls the original %lu times and the "
                       "port %lu times\n", current, *cmp_functions[f].ref,
                       *cmp_functions[f].port);
                fail();
            }
            if (checks == start) {
                printf("%s: its case checked nothing\n", current);
                fail();
            }
            ran++;
            printf("%-20s same, %lu checks", current, checks - start);
            if (ui_compared)
                printf(", %lu UI calls", ui_compared);
            printf("\n");
        }
    }
    if (ran == 0) {
        printf("no case ran\n");
        fail();
    }
    printf("compare: OK, %d cases; %d globals compared, %d more watched\n",
           ran, shared, n - shared);
    return 0;
}
