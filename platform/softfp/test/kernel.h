/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SOFTFP_KERNEL_H
#define SOFTFP_KERNEL_H
/* Input vector: a.hi a.lo b.hi b.lo fa fb i (7 words). */
#define KERNEL_IN 7
#define KERNEL_OUT_MAX 96
extern const char kernel_types[];
void kernel(const unsigned long *in, unsigned long *out);
#endif
