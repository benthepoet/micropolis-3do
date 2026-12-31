/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README.
 *
 * The 3DO's side of the core's platform (core/platform_api.h): files,
 * memory and strings. A file is read whole when it is opened. Nothing is
 * written: saving comes with M8. */
#include "types.h"
#include "mem.h"
#include "blockfile.h"
#include "debug.h"
#include "string.h"
#include "stdio.h"

#include "../../core/platform_api.h"
#include "../game/game.h"
#include "host.h"

char *ResourceDir = "ref/micropolis-activity/res/";
unsigned long host_seed = 1;

int
SeedValue(void)
{
    return (int)host_seed;
}

/* A block starts with its size, which FreeMem wants back. */
static void *
get_mem(int size, u32 type)
{
    s32 *p = (s32 *)AllocMem((s32)size + 8, type);

    if (p == NULL)
        GameFatal("out of memory");
    p[0] = (s32)size + 8;
    return p + 2;
}

void *
MemAllocZero(int size)
{
    return get_mem(size, MEMTYPE_ANY | MEMTYPE_FILL);
}

void *
MemAlloc(int size)
{
    return get_mem(size, MEMTYPE_ANY);
}

void
MemFree(void *p)
{
    s32 *block = (s32 *)p - 2;

    FreeMem(block, block[0]);
}

typedef struct HostFile {
    char *data;
    long size, at;
} HostFile;

static HostFile file;            /* the core has one open at a time */
static HostFile kept;            /* host_ready's */
static char kept_path[128];

/* The original's names may have "//" in them, which Portfolio can't open. */
static void
clean(char path[128], const char *name)
{
    int i;

    for (i = 0; *name != '\0' && i < 127; name++)
        if (!(*name == '/' && i > 0 && path[i - 1] == '/'))
            path[i++] = *name;
    path[i] = '\0';
}

static void *
load(const char *path, long *size)
{
    s32 n = 0;
    void *data = LoadFile((char *)path, &n, MEMTYPE_ANY);

    *size = (long)n;
    return data;
}

void
host_drop(void)
{
    if (kept.data != NULL)
        UnloadFile(kept.data);
    kept.data = NULL;
}

const char *
host_kept(void)
{
    return kept.data;
}

int
host_ready(const char *name, long size)
{
    char path[128];

    clean(path, name);
    if (kept.data != NULL && strcmp(path, kept_path) == 0)
        return 1;
    host_drop();
    strcpy(kept_path, path);
    kept.data = (char *)load(kept_path, &kept.size);
    if (kept.data != NULL && kept.size != size) {
        UnloadFile(kept.data);
        kept.data = NULL;
    }
    return kept.data != NULL;
}

void *
FileOpen(const char *name, const char *mode)
{
    char path[128];

    if (mode[0] != 'r')
        return NULL;
    if (file.data != NULL)
        GameFatal("two files open");
    clean(path, name);
    if (kept.data != NULL && strcmp(path, kept_path) == 0) {
        file = kept;
        kept.data = NULL;
    } else
        file.data = (char *)load(path, &file.size);
    file.at = 0;
    return file.data != NULL ? &file : NULL;
}

int
FileClose(void *f)
{
    (void)f;
    UnloadFile(file.data);
    file.data = NULL;
    return 0;
}

long
FileSize(void *f)
{
    (void)f;
    file.at = 0;
    return file.size;
}

int
FileRead(void *buf, int size, int len, void *f)
{
    long n = (file.size - file.at) / size;

    (void)f;
    if (n > len)
        n = len;
    memcpy(buf, file.data + file.at, (size_t)(n * size));
    file.at += n * size;
    return (int)n;
}

int
FileWrite(const void *buf, int size, int len, void *f)
{
    (void)buf;
    (void)size;
    (void)len;
    (void)f;
    return 0;
}

const char *
FileError(void)
{
    return "";
}

void
DebugPrint(const char *text)
{
    kprintf("%s", text);
}

/* As the original's GetResource (w_resrc.c): each file is read once, and
 * the core may write into it. */
char *
StringData(long id, long *size)
{
    static struct { long id, size; char *data; } all[8];
    char path[64];
    int i;

    for (i = 0; i < 8 && all[i].data != NULL; i++)
        if (all[i].id == id) {
            *size = all[i].size;
            return all[i].data;
        }
    sprintf(path, "%sstri.%ld", ResourceDir, id);
    if (i == 8)
        GameFatal("too many string files");
    all[i].id = id;
    all[i].data = (char *)load(path, &all[i].size);
    if (all[i].data == NULL)
        GameFatal(path);
    *size = all[i].size;
    return all[i].data;
}

/* statehash.c's fprintf, for its dump, which the disc never makes. */
int
host_no_dump(void *f, const char *format, ...)
{
    (void)f;
    (void)format;
    return 0;
}
