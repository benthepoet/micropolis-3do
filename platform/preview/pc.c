/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The preview's city on the PC: prints the checksum after a number of
 * frames, which the disc must reproduce (check.sh), and saves the map.
 *   pc CITY FRAMES [MAPFILE [ANIMATED]]
 * ANIMATED is the map as the display's own clock shows it (anim.h), at
 * CHECK_FRAME. With it, a second line gives animsum.h's number. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "city.h"
#include "../video/anim.h"
#include "animsum.h"

#ifdef ORIGINAL
/* Linked with the original's functions in place of the port's: the same
 * seed as SeedValue gives the port. */
extern int sim_rand(void), SeedRand(int seed);
int __wrap_RandomlySeedRand(void) { return SeedRand(1 ^ sim_rand()); }
/* The original reads its string files from ResourceDir, and its graphs
 * need memory that its own start-up gives them. */
extern char *ResourceDir;
extern int initGraphs(void);
/* The original's interface is Tcl, which isn't started. Its commands do
 * nothing here, as city.c's stand-ins for them do, except the one that
 * changes the city: a monster's roar draws its speed (core/platform_api.h,
 * UIMakeSound). */
extern int Rand(int range);
int Eval(char *buf)
{
    if (strstr(buf, "[MonsterSpeed]") != NULL)
        Rand(40);
    return 0;
}
#endif

int SeedValue(void) { return 1; }
void *MemAllocZero(int size) { return calloc(1, (size_t)size); }
void *MemAlloc(int size) { return malloc((size_t)size); }
void MemFree(void *p) { free(p); }

/* As a city file, for tools/m1/render.py. 0 if it can't. */
static int
save(const char *path, unsigned char *data, int animated)
{
    const unsigned short *map = city_map();
    long i;
    int ok;
    FILE *f;

    for (i = 0; i < 12000; i++) {
        int v = map[i];

        if (animated)
            v = ANIM_SHOWN(&anim, anim.frames[CHECK_FRAME], map, v, (int)(i / 100), (int)(i % 100),
                           CHECK_FRAME);
        data[3120 + i * 2] = (unsigned char)(v >> 8);
        data[3121 + i * 2] = (unsigned char)(v & 255);
    }
    f = fopen(path, "wb");
    if (f == NULL)
        return 0;
    ok = fwrite(data, 1, (size_t)CITY_BYTES, f) == (size_t)CITY_BYTES;
    return fclose(f) == 0 && ok;
}

/* The sprites that show, one a line: type, frame, x, y (city.h), into
 * MAPFILE.sprites, for render.py. 0 if it can't. */
static int
save_sprites(const char *map)
{
    CitySprite list[SHOWN_SPRITES];
    char path[1100];
    int i, n = city_sprites(list, SHOWN_SPRITES), ok = 1;
    FILE *f;

    if (strlen(map) > 1000)
        return 0;
    sprintf(path, "%s.sprites", map);
    if ((f = fopen(path, "w")) == NULL)
        return 0;
    for (i = 0; i < n; i++)
        ok &= fprintf(f, "%d %d %d %d\n", list[i].type, list[i].frame,
                      list[i].x, list[i].y) > 0;
    return fclose(f) == 0 && ok;
}

/* res/stri.301 beside the cities' folder, for the messages. 0 if it
 * can't be read. */
static int
res(const char *city)
{
    static char dir[1024], data[16384];
    char path[1100];
    const char *slash = strrchr(city, '/');
    size_t n = slash != NULL ? (size_t)(slash - city) : 1;
    long size;
    FILE *f;

    if (n + 8 > sizeof dir)
        return 0;
    memcpy(dir, slash != NULL ? city : ".", n);
    strcpy(dir + n, "/../res");
    sprintf(path, "%s/stri.301", dir);
    if ((f = fopen(path, "rb")) == NULL) {
        fprintf(stderr, "pc: can't read %s\n", path);
        return 0;
    }
    size = (long)fread(data, 1, sizeof data, f);
    fclose(f);
    if (size <= 0 || size == (long)sizeof data)
        return 0;
    city_strings(301, data, size);
#ifdef ORIGINAL
    ResourceDir = dir;
    initGraphs();
#endif
    return 1;
}

int
main(int argc, char **argv)
{
    static unsigned char data[CITY_BYTES];
    CityFacts facts;
    FILE *f;
    long i, n;

    if (argc < 3 || (f = fopen(argv[1], "rb")) == NULL ||
        fread(data, 1, (size_t)CITY_BYTES, f) != (size_t)CITY_BYTES) {
        fprintf(stderr, "pc: usage, or can't read the city\n");
        return 1;
    }
    fclose(f);
    n = atol(argv[2]);
    city_init();
    if (!res(argv[1]))
        return 1;
    /* PC_BEFORE=file and PC_BEFORE_FRAMES=n run another city for n frames
     * first, as switching cities with L and R does on the disc. */
    if (getenv("PC_BEFORE") != NULL) {
        static unsigned char before[CITY_BYTES];

        if ((f = fopen(getenv("PC_BEFORE"), "rb")) == NULL ||
            fread(before, 1, (size_t)CITY_BYTES, f) != (size_t)CITY_BYTES) {
            fprintf(stderr, "pc: can't read PC_BEFORE\n");
            return 1;
        }
        fclose(f);
        city_load(before);
        for (i = atol(getenv("PC_BEFORE_FRAMES")); i > 0; i--)
            city_step();
    }
    city_load(data);
    for (i = 0; i <= n; i++) {
        city_facts(&facts);
        if (i == n || i % 960 == 0)
            fprintf(stderr, "frame %ld: %d/%d, %ld people\n", i,
                    facts.month + 1, facts.year, facts.people);
        if (i < n)
            city_step();
    }
    anim_init();
    if (argc > 3 && (!save(argv[3], data, 0) || !save_sprites(argv[3])))
        return 1;
    if (argc > 4 && !save(argv[4], data, 1))
        return 1;
    printf("%08lx\n", city_checksum());
    if (argc > 4)
        printf("%08lx\n", anim_sum(city_map()));
    return 0;
}
