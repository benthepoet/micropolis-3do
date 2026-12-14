/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef BENCHMEM_H
#define BENCHMEM_H

/* Once, before now_us. */
void bench_start(void);

unsigned long now_us(void);

#endif
