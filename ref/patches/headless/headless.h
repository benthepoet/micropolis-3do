/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Headless reference: shared declarations for ref/patches/headless/.
 */
#ifndef HEADLESS_H
#define HEADLESS_H

#include <stdio.h>

/* driver.c */
void hl_fatal(char *msg);
void hl_calllog(char *cmd);

/* tk_events.c */
void hl_vclock_get(long *sec, long *usec);
int hl_run_idle(void);
int hl_do_one_event(void);

/* statehash.c */
unsigned long hl_hash_state(void);
unsigned long hl_dump_state(FILE *fp);
unsigned long hl_hash_bytes(unsigned long h, const unsigned char *p,
                            unsigned long n);
extern unsigned long hl_calllog_hash;

#endif
