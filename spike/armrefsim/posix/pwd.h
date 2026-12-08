/* SPDX-License-Identifier: GPL-3.0-or-later
 * ARMulator refsim: POSIX header for Norcroft. Declares only what the
 * pinned sources and the headless layer name, with Linux values where a
 * value is needed. spike/armrefsim/rt implements the calls the headless
 * runs reach; the rest stop the run with a message (rt/rt_posix.c).
 */
#ifndef ARMREF_PWD_H
#define ARMREF_PWD_H
#include <sys/types.h>
struct passwd {
  char *pw_name; char *pw_passwd; uid_t pw_uid; gid_t pw_gid;
  char *pw_gecos; char *pw_dir; char *pw_shell;
};
struct passwd *getpwnam(const char *name);
struct passwd *getpwuid(uid_t uid);
void endpwent(void);
#endif
