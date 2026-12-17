/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The self-test's string table cases: a list of tables, each with an array
 * of addresses into the file it was read from. They run against the
 * original's own code compiled twice (selftest.sh), not against core/. */
#include <string.h>

#include "compare.h"

extern char *ref_ResourceDir, *ResourceDir;
extern char **ref_GetResource(char *, long), **GetResource(char *, long);
extern int ref_GetIndString(char *, int, short);
extern int GetIndString(char *, int, short);
extern long ref_ResourceSize(char **), ResourceSize(char **);

/* The four files and their lines (res/stri.*). */
#define FILES 4
static const int id[FILES] = { 202, 219, 301, 356 };
static const short lines[FILES] = { 20, 27, 64, 19 };

static char dir[] = "ref/micropolis-activity/res";

/* Each line of each file, the files in an order of their own, each line
 * checked: memory first, then the text. With `loaded`, both sides have
 * read the files before the case, as the port's platform will: GetIndString
 * then allocates only the table and its lines. */
static void
strings(int loaded)
{
    char a[256], b[256];
    int round, f, k;
    short n;

    ref_ResourceDir = dir;
    if (loaded) {
        cmp_sync();
        for (f = 0; f < FILES; f++) {
            ref_GetResource("stri", id[f]);
            GetResource("stri", id[f]);
        }
    }
    for (round = 0; round < 2; round++)
        for (k = 0; k < FILES; k++) {
            f = (int)((k * 3 + round) % FILES);
            for (n = 1; n <= lines[f]; n++) {
                cmp_sync();
                ref_GetIndString(a, id[f], n);
                GetIndString(b, id[f], n);
                cmp_check("file, line", id[f], n);
                cmp_result("file, line: the texts differ", id[f], n, 0,
                           strcmp(a, b) != 0);
            }
        }
}

static void run_GetIndString(void) { strings(0); }
static void run_loaded(void) { strings(1); }

static void
run_GetResource(void)
{
    int f;

    ref_ResourceDir = dir;
    for (f = 0; f < FILES; f++) {
        char **a, **b;

        cmp_sync();
        a = ref_GetResource("stri", id[f]);
        b = GetResource("stri", id[f]);
        cmp_pointer("file", id[f], 0, a, b);
        cmp_result("file: size", id[f], 0, ref_ResourceSize(a),
                   ResourceSize(b));
        cmp_check("file", id[f], 0);
    }
}

const CmpCase cases_selftest_string[] = {
    { "GetIndString", run_GetIndString },
    { "GetIndString", run_loaded },
    { "GetResource", run_GetResource },
    { "ResourceSize", run_GetResource },
    { 0, 0 }
};
