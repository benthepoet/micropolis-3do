/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Function-level comparison: the original and the port in one program.
 * See README.md. The original's symbols start with ref_. A static
 * variable `x` of file.c is file__x in the port, ref_file__x in the
 * original. */
#ifndef COMPARE_H
#define COMPARE_H

typedef struct {
    const char *function;       /* the ported function this case tests */
    void (*run)(void);
} CmpCase;

/* Give the port the original's state. Call it after setting up the
 * original's globals, before calling either function. */
void cmp_sync(void);

/* Every global must now agree. `what` describes the inputs. */
void cmp_check(const char *what, long a, long b);

/* One pair of results must agree. */
void cmp_result(const char *what, long a, long b, long ref, long port);

/* One pair of returned addresses must mean the same place. */
void cmp_pointer(const char *what, long a, long b, const void *ref,
                 const void *port);

/* The port makes a UI call. `text` is the command as the original would
 * send it to Tcl, unevaluated. The cases' stand-ins for the UI functions of
 * core/platform_api.h call this, then do what STUB_SPEC says the call does
 * to the simulation. */
void cmp_ui(const char *text);

/* The cases provide this one. The engine calls it when the original makes a
 * UI call, after logging it, in place of Tcl. It does to the original's
 * state what STUB_SPEC says the call does. */
void cmp_ui_effect(const char *text);

/* Test inputs: the same sequence in every run. */
unsigned long cmp_random(void);

/* Every tests/compare/<name>.c defines `const CmpCase cases_<name>[]`,
 * ending with a null function name. */
#endif
