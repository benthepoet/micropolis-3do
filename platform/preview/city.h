/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A running city, for the preview disc (README.md). city.c is plain C89
 * and knows nothing of the 3DO, so the PC runs the same steps. */
#ifndef CITY_H
#define CITY_H

#define CITY_BYTES 27120L

typedef struct CityFacts {
    int year, month;             /* month 0 to 11 */
    long people;
} CityFacts;

void city_init(void);
/* data: a city file, big-endian as on disc. */
void city_load(const unsigned char *data);
/* One frame of the simulation, with what is ported so far. */
void city_step(void);
const unsigned short *city_map(void);
void city_facts(CityFacts *facts);
unsigned long city_checksum(void);

#endif
