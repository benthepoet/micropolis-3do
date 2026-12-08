/* SPDX-License-Identifier: GPL-3.0-or-later
 * ARMulator refsim: POSIX header for Norcroft. Declares only what the
 * pinned sources and the headless layer name, with Linux values where a
 * value is needed. spike/armrefsim/rt implements the calls the headless
 * runs reach; the rest stop the run with a message (rt/rt_posix.c).
 */
#ifndef ARMREF_PTHREAD_H
#define ARMREF_PTHREAD_H
/* Needed only because the image's X11 <Xthreads.h> includes it. Types
   only; nothing calls these. */
typedef unsigned long pthread_t;
typedef unsigned int pthread_key_t;
typedef struct { int opaque[12]; } pthread_cond_t;
typedef struct { int opaque[6]; } pthread_mutex_t;
#define PTHREAD_MUTEX_INITIALIZER { { 0 } }
#endif
