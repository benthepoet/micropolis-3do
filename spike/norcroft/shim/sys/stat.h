/* SPDX-License-Identifier: GPL-3.0-or-later
 * M0a Norcroft spike: header shim. The 3DO has no such header. This
 * declares only what the pinned sim sources name; nothing here is
 * implemented. Not part of core/.
 */
#ifndef SHIM_SYS_STAT_H
#define SHIM_SYS_STAT_H
struct stat { long st_size; int st_mode; };
int stat(const char *path, struct stat *buf);
#endif
