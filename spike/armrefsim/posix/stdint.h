/* SPDX-License-Identifier: GPL-3.0-or-later
 * ARMulator refsim: POSIX header for Norcroft. Declares only what the
 * pinned sources and the headless layer name, with Linux values where a
 * value is needed. spike/armrefsim/rt implements the calls the headless
 * runs reach; the rest stop the run with a message (rt/rt_posix.c).
 */
#ifndef ARMREF_STDINT_H
#define ARMREF_STDINT_H
/* C99 header, needed only because the image's X11 <Xlibint.h> includes
   it. Not used by the pinned sources. ILP32 widths. */
typedef signed char int8_t;
typedef short int16_t;
typedef int int32_t;
typedef unsigned char uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int uint32_t;
typedef int intptr_t;
typedef unsigned int uintptr_t;
#endif
