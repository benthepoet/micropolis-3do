/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The platform's side of core/platform_api.h, for the comparison. The
 * seeds are in seed.c, with the case that sets them. */

extern void *cmp_port_malloc(unsigned int n);
extern void *cmp_port_calloc(unsigned int n, unsigned int size);
extern void cmp_port_free(void *p);

/* The port's memory area (tests/harness/compare/README.md). */
void *
MemAllocZero(int size)
{
    return cmp_port_calloc((unsigned int)size, 1);
}

void *
MemAlloc(int size)
{
    return cmp_port_malloc((unsigned int)size);
}

void
MemFree(void *p)
{
    cmp_port_free(p);
}
