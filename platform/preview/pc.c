/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The preview's city on the PC: prints the checksum after a number of
 * frames, which the disc must reproduce (check.sh), and saves the map.
 *   pc CITY FRAMES [MAPFILE] */
#include <stdio.h>
#include <stdlib.h>
#include "city.h"

#ifdef ORIGINAL
/* Linked with the original's functions in place of the port's: the same
 * seed as SeedValue gives the port. */
extern int sim_rand(void), SeedRand(int seed);
int __wrap_RandomlySeedRand(void) { return SeedRand(1 ^ sim_rand()); }
#endif

int SeedValue(void) { return 1; }
void *MemAllocZero(int size) { return calloc(1, (size_t)size); }
void *MemAlloc(int size) { return malloc((size_t)size); }
void MemFree(void *p) { free(p); }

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
    city_load(data);
    for (i = 0; i <= n; i++) {
        city_facts(&facts);
        if (i == n || i % 960 == 0)
            fprintf(stderr, "frame %ld: %d/%d, %ld people\n", i,
                    facts.month + 1, facts.year, facts.people);
        if (i < n)
            city_step();
    }
    if (argc > 3) {
        /* As a city file, for tools/m1/render.py. */
        const unsigned short *map = city_map();

        for (i = 0; i < 12000; i++) {
            data[3120 + i * 2] = (unsigned char)(map[i] >> 8);
            data[3121 + i * 2] = (unsigned char)(map[i] & 255);
        }
        f = fopen(argv[3], "wb");
        if (f == NULL || fwrite(data, 1, (size_t)CITY_BYTES, f) != (size_t)CITY_BYTES ||
            fclose(f) != 0)
            return 1;
    }
    printf("%08lx\n", city_checksum());
    return 0;
}
