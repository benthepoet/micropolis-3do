/* SPDX-License-Identifier: GPL-3.0-or-later
 * ARMulator refsim: POSIX header for Norcroft. Declares only what the
 * pinned sources and the headless layer name, with Linux values where a
 * value is needed. spike/armrefsim/rt implements the calls the headless
 * runs reach; the rest stop the run with a message (rt/rt_posix.c).
 */
#ifndef ARMREF_FCNTL_H
#define ARMREF_FCNTL_H
#include <sys/types.h>
#include <errno.h>
#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR 2
#define O_ACCMODE 3
#define O_CREAT 0100
#define O_EXCL 0200
#define O_NOCTTY 0400
#define O_TRUNC 01000
#define O_APPEND 02000
#define O_NONBLOCK 04000
#define O_NDELAY O_NONBLOCK
#define F_GETFD 1
#define F_SETFD 2
#define F_GETFL 3
#define F_SETFL 4
#define FD_CLOEXEC 1
int open(const char *path, int flags, ...);
int creat(const char *path, mode_t mode);
int fcntl(int fd, int cmd, ...);
/* errno. Norcroft's <errno.h> declares `volatile int __errno` and maps
   errno to it; tclunix.h then declares `extern int errno`, which
   Norcroft rejects as a type disagreement. tclunix.h includes this file
   right after <errno.h>, so errno is mapped here to a plain int the
   runtime keeps equal to __errno. */
#undef errno
#define errno __rt_errno
extern int __rt_errno;
/* Linux errno values. Norcroft's <errno.h> numbers EDOM, ERANGE and
   ESIGNUM 1-3, which collide with Linux's EPERM, ENOENT and ESRCH in
   Tcl's errno-name switch (tclunxst.c). Only the runtime sets errno, so
   use Linux's numbers throughout. */
#undef EDOM
#undef ERANGE
#undef ESIGNUM
#define EDOM 33
#define ERANGE 34
#ifndef ENOENT
#define ENOENT 2
#endif
#ifndef EINTR
#define EINTR 4
#endif
#ifndef EBADF
#define EBADF 9
#endif
#ifndef ECHILD
#define ECHILD 10
#endif
#ifndef EACCES
#define EACCES 13
#endif
#ifndef EEXIST
#define EEXIST 17
#endif
#ifndef ENOTDIR
#define ENOTDIR 20
#endif
#ifndef EINVAL
#define EINVAL 22
#endif
#endif
