/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The platform's side of core/platform_api.h, for the comparison. The
 * seeds are in seed.c, with the case that sets them. */
#include <stdio.h>
#include <stdlib.h>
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

void
UISetSpeed(int speed)
{
    char text[64];

    sprintf(text, "UISetSpeed %d", speed);
    cmp_ui(text);
}

void
UISetGameLevel(int level)
{
    char text[64];

    sprintf(text, "UISetGameLevel %d", level);
    cmp_ui(text);
}

void
UISetCityName(const char *name)
{
    char text[1024];

    sprintf(text, "UISetCityName {%s}", name);
    cmp_ui(text);
}

void
UISetFunds(const char *funds)
{
    char text[256];

    sprintf(text, "UISetFunds {%s}", funds);
    cmp_ui(text);
}

/* The clock is the original's virtual clock (ref/patches/headless), and
 * the idle queue is kept here as jobs, for the cases to compare with the
 * original's queue. ClockCancel remembers the last token. */
extern void ref_hl_vclock_get(long *sec, long *usec);

#define IDLE_MAX 64
int cmp_idle[IDLE_MAX], cmp_idle_count, cmp_cancelled;

void
ClockNow(long *sec, long *usec)
{
    ref_hl_vclock_get(sec, usec);
}

void
ClockIdle(int job)
{
    if (cmp_idle_count == IDLE_MAX) {
        printf("seams: the idle queue is full\n");
        exit(1);
    }
    cmp_idle[cmp_idle_count++] = job;
}

void
ClockIdleCancel(int job)
{
    int i, j;

    for (i = 0, j = 0; i < cmp_idle_count; i++)
        if (cmp_idle[i] != job)
            cmp_idle[j++] = cmp_idle[i];
    cmp_idle_count = j;
}

void
ClockCancel(int token)
{
    cmp_cancelled = token;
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
