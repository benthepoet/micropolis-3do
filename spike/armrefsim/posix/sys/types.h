/* SPDX-License-Identifier: GPL-3.0-or-later
 * ARMulator refsim: POSIX header for Norcroft. Declares only what the
 * pinned sources and the headless layer name, with Linux values where a
 * value is needed. spike/armrefsim/rt implements the calls the headless
 * runs reach; the rest stop the run with a message (rt/rt_posix.c).
 */
#ifndef ARMREF_SYS_TYPES_H
#define ARMREF_SYS_TYPES_H
#include <stddef.h>
#include <time.h>
typedef unsigned char u_char;
typedef unsigned short u_short;
typedef unsigned int u_int;
typedef unsigned long u_long;
typedef unsigned short ushort;
typedef unsigned int uint;
typedef int pid_t;
typedef unsigned int uid_t;
typedef unsigned int gid_t;
typedef long off_t;
typedef unsigned int mode_t;
typedef unsigned long dev_t;
typedef unsigned long ino_t;
typedef unsigned int nlink_t;
typedef char *caddr_t;
typedef int ssize_t;
typedef int key_t;
/* Signals. Norcroft's built-in <signal.h> can't be replaced with -I.
   It numbers its ANSI signals 1-9, lacks the POSIX ones the sources
   name, and Tcl's signal-name switch (tclunxst.c) then has duplicate
   cases. The runtime never delivers a signal, so renumber them all with
   Linux's values. */
#include <signal.h>
#undef SIGABRT
#undef SIGFPE
#undef SIGILL
#undef SIGINT
#undef SIGSEGV
#undef SIGTERM
#undef SIGSTAK
#undef SIGUSR1
#undef SIGUSR2
#undef SIGOSERROR
#define SIGHUP 1
#define SIGINT 2
#define SIGQUIT 3
#define SIGILL 4
#define SIGABRT 6
#define SIGFPE 8
#define SIGKILL 9
#define SIGUSR1 10
#define SIGSEGV 11
#define SIGUSR2 12
#define SIGPIPE 13
#define SIGALRM 14
#define SIGTERM 15
#define SIGCHLD 17
#endif
