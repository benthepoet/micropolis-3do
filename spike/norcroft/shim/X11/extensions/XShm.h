/* SPDX-License-Identifier: GPL-3.0-or-later
 * M0a Norcroft spike: header shim. The 3DO has no such header. This
 * declares only what the pinned sim sources name; nothing here is
 * implemented. Not part of core/.
 */
#ifndef SHIM_XSHM_H
#define SHIM_XSHM_H
typedef struct { unsigned long shmseg; int shmid; char *shmaddr; Bool readOnly; } XShmSegmentInfo;
#endif
