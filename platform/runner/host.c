/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README.
 *
 * The script runner's host: files, memory and strings, from the C library.
 * SeedValue is in runner.c. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../core/platform_api.h"
#include "../game/game.h"

char *ResourceDir;

void *
FileOpen(const char *name, const char *mode)
{
    return fopen(name, mode[0] == 'w' ? "wb" : "rb");
}

int
FileClose(void *f)
{
    return fclose((FILE *)f);
}

long
FileSize(void *f)
{
    long size;

    fseek((FILE *)f, 0L, SEEK_END);
    size = ftell((FILE *)f);
    fseek((FILE *)f, 0L, SEEK_SET);
    return size;
}

int
FileRead(void *buf, int size, int len, void *f)
{
    return (int)fread(buf, (size_t)size, (size_t)len, (FILE *)f);
}

int
FileWrite(const void *buf, int size, int len, void *f)
{
    return (int)fwrite(buf, (size_t)size, (size_t)len, (FILE *)f);
}

const char *
FileError(void)
{
    return errno ? strerror(errno) : "";
}

void *
MemAllocZero(int size)
{
    void *p = calloc(1, (size_t)size);

    if (p == NULL)
        GameFatal("out of memory");
    return p;
}

/* Filled with a pattern: the original must not depend on what new memory
 * holds, and a run that did would differ from the reference. */
void *
MemAlloc(int size)
{
    void *p = malloc((size_t)size);

    if (p == NULL)
        GameFatal("out of memory");
    memset(p, 0xa5, (size_t)size);
    return p;
}

void
MemFree(void *p)
{
    free(p);
}

void
DebugPrint(const char *text)
{
    fputs(text, stderr);
}

/* As the original's GetResource (w_resrc.c): each file is read once. */
typedef struct Strings {
    struct Strings *next;
    long id, size;
    char *data;
} Strings;

char *
StringData(long id, long *size)
{
    static Strings *all;
    char path[512];
    Strings *s;
    FILE *f;

    for (s = all; s != NULL; s = s->next)
        if (s->id == id) {
            *size = s->size;
            return s->data;
        }
    if (strlen(ResourceDir) > sizeof path - 32)
        GameFatal("the path of the resources is too long");
    sprintf(path, "%s/stri.%ld", ResourceDir, id);
    f = fopen(path, "rb");
    if (f == NULL)
        GameFatal(path);
    s = (Strings *)MemAlloc((int)sizeof *s);
    s->id = id;
    s->size = FileSize(f);
    s->data = (char *)MemAlloc((int)s->size);
    if (FileRead(s->data, 1, (int)s->size, f) != s->size)
        GameFatal(path);
    fclose(f);
    s->next = all;
    all = s;
    *size = s->size;
    return s->data;
}
