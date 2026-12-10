/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * ARMulator refsim runtime: internal declarations.
 *
 * A small freestanding C library for running the Norcroft-built
 * reference in armsd. The devkit's clib.lib targets Portfolio, so it
 * can't run in the ARMulator. Output and files go through the Demon
 * semihosting SWIs (rt_arm.s).
 *
 * The rule for this runtime: what the headless runs reach is
 * implemented to give the results glibc gives the gcc reference. What
 * they don't reach stops the run through rt_unsupported(), so a gap
 * shows up as a failed run, never as a silent difference.
 */
#ifndef RT_H
#define RT_H

/* rt_arm.s */
extern void rt_swi_write0(const char *s);
extern void rt_swi_exit(void);
extern int rt_swi_open(const char *name, int mode);
extern int rt_swi_close(int handle);
extern int rt_swi_write(int handle, const void *buf, unsigned int len);
extern int rt_swi_read(int handle, void *buf, unsigned int len);
extern int rt_swi_seek(int handle, long pos);
extern long rt_swi_flen(int handle);

/* Demon SWI_Open modes (the fopen mode strings, in this order). */
#define RT_OPEN_R    0
#define RT_OPEN_RB   1
#define RT_OPEN_W    4
#define RT_OPEN_WB   5
#define RT_OPEN_A    8
#define RT_OPEN_AB   9

/* rt_core.c */
void rt_unsupported(const char *name);
void rt_set_errno(int e);
void rt_console(const char *s);
void rt_console_num(long n);
void rt_flush_all(void);

/* rt_malloc.c */
void rt_heap_init(char *base, char *top);
unsigned long rt_heap_least_free(void);

/* rt_stdio.c */
void rt_stdio_init(const char *stdout_path);

#endif
