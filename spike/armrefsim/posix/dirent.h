/* SPDX-License-Identifier: GPL-3.0-or-later
 * ARMulator refsim: POSIX header for Norcroft. Declares only what the
 * pinned sources and the headless layer name, with Linux values where a
 * value is needed. spike/armrefsim/rt implements the calls the headless
 * runs reach; the rest stop the run with a message (rt/rt_posix.c).
 */
#ifndef ARMREF_DIRENT_H
#define ARMREF_DIRENT_H
#include <sys/types.h>
struct dirent { ino_t d_ino; char d_name[256]; };
typedef struct ARMREF_DIR DIR;
DIR *opendir(const char *path);
struct dirent *readdir(DIR *d);
int closedir(DIR *d);
#endif
