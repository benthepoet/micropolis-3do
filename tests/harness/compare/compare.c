/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The comparison engine. build.py writes the tables it reads. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "compare.h"

typedef struct {
    const char *name;
    unsigned char *port;        /* null: the port has no such global */
    unsigned char *ref;
    unsigned long size;
} CmpGlobal;

/* How often the cases called a ported function and its original. */
typedef struct {
    const char *name;
    unsigned long *port;
    unsigned long *ref;
} CmpFunction;

extern const CmpGlobal cmp_globals[];
extern const CmpFunction cmp_functions[];
extern const CmpCase *const cmp_cases[];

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

void
cmp_sync(void)
{
    const CmpGlobal *g;
    int i;

    for (g = cmp_globals, i = 0; g->name; g++, i++) {
        memcpy(before[i], g->ref, g->size);
        if (g->port)
            memcpy(g->port, g->ref, g->size);
    }
    synced = 1;
}

/* Every global of the port against the original's. With `watch`, also
 * the original's other globals against their values at cmp_sync. */
static void
compare_globals(const char *what, long a, long b, int watch)
{
    const CmpGlobal *g;
    unsigned long k;
    int i, bad = 0;

    for (g = cmp_globals, i = 0; g->name; g++, i++) {
        const unsigned char *want = g->ref;
        const unsigned char *got = g->port ? g->port : before[i];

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
    if (bad)
        fail();
}

void
cmp_check(const char *what, long a, long b)
{
    if (!synced) {
        printf("%s: cmp_check without cmp_sync\n", current);
        fail();
    }
    synced = 0;
    checks++;
    compare_globals(what, a, b, 1);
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

/* Usage: compare [FUNCTION]: every case, or one function's. */
int
main(int argc, char **argv)
{
    const CmpGlobal *g;
    int i, f, n, missing = 0, shared = 0, ran = 0;

    for (n = 0; cmp_globals[n].name; n++)
        ;
    before = malloc((n + 1) * sizeof *before);
    for (g = cmp_globals, i = 0; g->name; g++, i++) {
        before[i] = malloc(g->size);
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
            current = c->function;
            c->run();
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
            printf("%-20s same, %lu checks\n", current, checks - start);
        }
    }
    if (ran == 0) {
        printf("no case ran\n");
        fail();
    }
    printf("compare: OK, %d functions; %d globals compared, %d more watched\n",
           ran, shared, n - shared);
    return 0;
}
