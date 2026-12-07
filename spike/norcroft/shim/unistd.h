/* SPDX-License-Identifier: GPL-3.0-or-later
 * M0a Norcroft spike: header shim. The 3DO has no such header.
 * glibc's headers pull <string.h> in transitively, and the pinned
 * sources rely on that (s_fileio.c calls strerror without including
 * it). Norcroft's built-in headers don't, so include it here.
 */
#include <string.h>
