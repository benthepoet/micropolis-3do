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

/* At most this many sprites are shown. The original makes at most one of
 * each of its 8 types, but explosions make more. */
#define SHOWN_SPRITES 16

typedef struct CitySprite {
    int x, y;                    /* its top left corner, in map pixels */
    int type, frame;             /* type 1 to 8, frame from 1 */
} CitySprite;

void city_init(void);
/* The bytes of res/stri.<id>, which the core reads and writes into
 * (core/platform_api.h, StringData). Give 301, the messages, before
 * city_load. It holds 4 files: a fifth id is ignored. */
void city_strings(long id, char *data, long size);
/* data: a city file, big-endian as on disc. */
void city_load(const unsigned char *data);
/* One frame of the simulation and the sprites. */
void city_step(void);
const unsigned short *city_map(void);
/* Up to max of the sprites that show, into out. Returns how many. */
int city_sprites(CitySprite *out, int max);
void city_facts(CityFacts *facts);
unsigned long city_checksum(void);

#endif
