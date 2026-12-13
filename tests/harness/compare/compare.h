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

/* Test inputs: the same sequence in every run. */
unsigned long cmp_random(void);

/* Every tests/compare/<name>.c defines `const CmpCase cases_<name>[]`,
 * ending with a null function name. */
#endif
