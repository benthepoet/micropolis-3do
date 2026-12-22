/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The self-test's cases for the city's names: CityFileName, always null or
 * in allocated memory, and CityName, there or constant text. They run
 * against the original's own code compiled twice (selftest.sh). */
#include <string.h>

#include "compare.h"

extern char *ref_CityName, *CityName, *ref_CityFileName;
extern int ref_setAnyCityName(char *), setAnyCityName(char *);
extern int ref_SimCmdCityFileName(void *, int, char **);
extern int SimCmdCityFileName(void *, int, char **);
extern char *ref_NewPtr(int), *NewPtr(int);

/* A Tcl_Interp starts with its result; the command uses no more of it. */
struct interp {
    char *result;
    char rest[1024];
};

/* The command gives a new name as many bytes as the command's own name has,
 * so that name is longer than any used here. */
static char command[] = "a name with more letters than the files have";

static void
run_SimCmdCityFileName(void)
{
    static char *const names[] = {
        "a.cty", "", "", "cities/kobe.cty", "b", "c.cty"
    };
    static struct interp ref, port;
    char a[64], b[64];
    char *argv[3];
    int i;

    ref.result = a;
    port.result = b;
    argv[0] = command;
    argv[1] = "CityFileName";
    for (i = 0; i < 6; i++) {
        argv[2] = names[i];
        cmp_sync();
        cmp_result("name", i, 0,
                   ref_SimCmdCityFileName(&ref, 3, argv),
                   SimCmdCityFileName(&port, 3, argv));
        cmp_check("name", i, 0);
        cmp_result("name: the results differ", i, 0, 0, strcmp(a, b) != 0);
    }
    /* One the original set alone: the port must free its own copy. */
    argv[2] = "alone.cty";
    cmp_sync();
    ref_CityFileName = ref_NewPtr(32);
    NewPtr(32);
    cmp_sync();
    cmp_result("alone", 0, 0, ref_SimCmdCityFileName(&ref, 3, argv),
               SimCmdCityFileName(&port, 3, argv));
    cmp_check("alone", 0, 0);
}

/* Constant text, each side's own copy, with the same text allocated but not
 * used, then text in allocated memory, then
 * a name the original alone was given there. */
static void
run_setAnyCityName(void)
{
    static char ref_text[] = "Tokyo", text[] = "Tokyo";
    char *p, *q;

    p = ref_NewPtr(32);
    q = NewPtr(32);
    strcpy(p, "Tokyo");
    strcpy(q, "Tokyo");
    cmp_sync();
    ref_setAnyCityName(ref_text);
    setAnyCityName(text);
    cmp_check("constant", 0, 0);
    cmp_sync();
    cmp_result("cmp_sync leaves the port's own", 0, 0, 1, CityName == text);
    cmp_check("constant, after cmp_sync", 0, 0);
    cmp_sync();
    p = ref_NewPtr(32);
    q = NewPtr(32);
    strcpy(p + 7, "kobe");
    strcpy(q + 7, "kobe");
    ref_setAnyCityName(p + 7);
    setAnyCityName(q + 7);
    cmp_check("allocated", 0, 0);
    ref_CityName = p + 8;
    cmp_sync();
    cmp_check("allocated, after cmp_sync", 0, 0);
    ref_CityName = NULL;
    cmp_sync();
    cmp_check("none", 0, 0);
}

const CmpCase cases_selftest_names[] = {
    { "SimCmdCityFileName", run_SimCmdCityFileName },
    { "setAnyCityName", run_setAnyCityName },
    { 0, 0 }
};
