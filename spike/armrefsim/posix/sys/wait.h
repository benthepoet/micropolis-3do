/* SPDX-License-Identifier: GPL-3.0-or-later
 * ARMulator refsim: POSIX header for Norcroft. Declares only what the
 * pinned sources and the headless layer name, with Linux values where a
 * value is needed. spike/armrefsim/rt implements the calls the headless
 * runs reach; the rest stop the run with a message (rt/rt_posix.c).
 */
#ifndef ARMREF_SYS_WAIT_H
#define ARMREF_SYS_WAIT_H
#include <sys/types.h>
#define WNOHANG 1
#define WUNTRACED 2
pid_t wait(int *status);
pid_t waitpid(pid_t pid, int *status, int options);
#endif
