/* SPDX-License-Identifier: GPL-3.0-or-later
 * M0a Norcroft spike: header shim. The 3DO has no such header. This
 * declares only what the pinned sim sources name; nothing here is
 * implemented. Not part of core/.
 */
#ifndef SHIM_SYS_TYPES_H
#define SHIM_SYS_TYPES_H
typedef unsigned int u_int;
typedef unsigned short u_short;
typedef unsigned char u_char;
typedef unsigned long u_long;
typedef long off_t;
#endif
