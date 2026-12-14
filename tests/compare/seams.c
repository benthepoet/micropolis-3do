/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The platform's side of core/platform_api.h, for the comparison. The
 * seeds are in seed.c, with the case that sets them. */
#include <stdio.h>
#include <string.h>
#include "compare.h"

extern void *cmp_port_malloc(unsigned int n);
extern void *cmp_port_calloc(unsigned int n, unsigned int size);
extern void cmp_port_free(void *p);

extern short ref_Rand(short), Rand(short);

/* What the original's UI calls do to its state (docs/STUB_SPEC.md): a
 * monster's roar draws its speed. */
void
cmp_ui_effect(const char *text)
{
    if (strstr(text, "[MonsterSpeed]"))
        ref_Rand(40);
}

void
UIInitializeSound(void)
{
    cmp_ui("UIInitializeSound");
}

void
UIMakeSound(const char *channel, const char *id)
{
    char text[256];

    sprintf(text, "UIMakeSound \"%s\" \"%s\"", channel, id);
    cmp_ui(text);
    if (strstr(id, "[MonsterSpeed]"))
        Rand(40);
}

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
