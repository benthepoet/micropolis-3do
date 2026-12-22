/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The port's state hash (statehash.c). */
#ifndef STATEHASH_H
#define STATEHASH_H

#include <stdio.h>

unsigned long state_hash(void);
/* The same, also writing every value it covers (tests/harness/README.md,
 * "Dump format"). */
unsigned long state_dump(FILE *f);

#endif
