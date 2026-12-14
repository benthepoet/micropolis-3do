/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README.
 *
 * Writes loadtest.h: what loadtest.c's cities must end as. It runs them one
 * after another in one process, as the disc does, because the random numbers
 * carry on from one city to the next.
 *   loadpc STEPS CITYDIR CITY... */
#include <stdio.h>
#include <stdlib.h>
#include "city.h"

int SeedValue(void) { return 1; }
void *MemAllocZero(int size) { return calloc(1, (size_t)size); }
void *MemAlloc(int size) { return malloc((size_t)size); }
void MemFree(void *p) { free(p); }

int
main(int argc, char **argv)
{
    static unsigned char data[CITY_BYTES];
    char path[512];
    long i, steps;
    int n;
    FILE *f;

    if (argc < 4)
        return 1;
    steps = atol(argv[1]);
    printf("#define STEPS %ldL\n#define EXPECTED", steps);
    city_init();
    for (n = 3; n < argc; n++) {
        sprintf(path, "%.400s/%.60s.cty", argv[2], argv[n]);
        f = fopen(path, "rb");
        if (f == NULL || fread(data, 1, (size_t)CITY_BYTES, f) != (size_t)CITY_BYTES) {
            fprintf(stderr, "loadpc: can't read %s\n", path);
            return 1;
        }
        fclose(f);
        city_load(data);
        for (i = 0; i < steps; i++)
            city_step();
        printf(" \\\n    { \"cities/%s.cty\", \"%s\", 0x%08lxUL },", argv[n],
               argv[n], city_checksum());
    }
    printf("\n");
    return 0;
}
