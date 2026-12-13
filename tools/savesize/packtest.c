/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Tests platform/save/citypack.c on input no city would give it. Built
 * with the address and undefined-behaviour sanitizers.
 *
 *     packtest file.cty ...
 *
 * - Any words at all must round-trip: random ones, one repeated, and
 *   real cities with random changes.
 * - Damaged and cut-off saves must unpack to something, inside the
 *   buffers.
 * - A save that doesn't fit must give its size and write nothing past
 *   the end.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "citypack.h"

static CityPack cp;
static unsigned int seed = 1;

static unsigned int
rnd(void)
{
	seed ^= seed << 13;
	seed ^= seed >> 17;
	seed ^= seed << 5;
	return seed;
}

/* Exactly sized heap blocks, so the sanitizer sees any overrun. */
static int
trip(const unsigned short *words, const char *what)
{
	unsigned short *copy, *back;
	unsigned char *big, *packed;
	int size, small, i;

	copy = malloc(CITYPACK_WORDS * 2);
	back = malloc(CITYPACK_WORDS * 2);
	big = malloc(65536);
	if (copy == NULL || back == NULL || big == NULL)
		exit(2);
	memcpy(copy, words, CITYPACK_WORDS * 2);
	size = CityPackEncode(&cp, copy, big, 65536);
	if (size > 65536 || memcmp(copy, words, CITYPACK_WORDS * 2) != 0) {
		printf("FAILED: packing %s\n", what);
		exit(1);
	}
	packed = malloc((size_t)size);
	if (packed == NULL)
		exit(2);
	memcpy(packed, big, (size_t)size);
	memset(back, 0xff, CITYPACK_WORDS * 2);
	CityPackDecode(&cp, packed, size, back);
	if (memcmp(back, words, CITYPACK_WORDS * 2) != 0) {
		printf("FAILED: round trip of %s\n", what);
		exit(1);
	}

	/* Damage it, then cut it short. */
	for (i = 0; i < 4; i++) {
		packed[rnd() % (unsigned int)size] ^= (unsigned char)(1 + rnd() % 255);
		CityPackDecode(&cp, packed, size, back);
	}
	small = (int)(rnd() % (unsigned int)size);
	free(packed);
	packed = malloc((size_t)small + 1);
	if (packed == NULL)
		exit(2);
	CityPackDecode(&cp, packed + 1, 0, back);
	packed[small] = 0x5a;
	if (CityPackEncode(&cp, copy, packed, small) != size ||
	    packed[small] != 0x5a || memcmp(packed, big, (size_t)small) != 0) {
		printf("FAILED: %s into too little space\n", what);
		exit(1);
	}
	CityPackDecode(&cp, packed, small, back);
	free(packed);
	free(big);
	free(back);
	free(copy);
	return size;
}

int
main(int argc, char **argv)
{
	static unsigned short words[CITYPACK_WORDS], city[CITYPACK_WORDS];
	static unsigned char raw[CITYPACK_WORDS * 2];
	int i, k, n, tests;
	FILE *f;

	tests = 0;
	for (i = 0; i < 4; i++) {
		static const unsigned short same[4] = { 0, 0xffff, 0x8000, 0x7fff };

		for (k = 0; k < CITYPACK_WORDS; k++)
			words[k] = same[i];
		trip(words, "one repeated word");
		tests++;
	}
	/* Every one of the 65,536 tile and flag words. */
	for (i = 0; i < 6; i++) {
		for (k = 0; k < CITYPACK_WORDS; k++)
			words[k] = (unsigned short)(i * 12000 + k);
		trip(words, "counting words");
		tests++;
	}
	for (i = 0; i < 50; i++) {
		for (k = 0; k < CITYPACK_WORDS; k++)
			words[k] = (unsigned short)rnd();
		n = trip(words, "random words");
		tests++;
	}
	printf("packtest: random words take %d bytes\n", n);
	for (i = 1; i < argc; i++) {
		f = fopen(argv[i], "rb");
		if (f == NULL || fread(raw, 1, sizeof raw, f) != sizeof raw) {
			fprintf(stderr, "packtest: cannot read %s\n", argv[i]);
			return 2;
		}
		fclose(f);
		for (k = 0; k < CITYPACK_WORDS; k++)
			city[k] = (unsigned short)(raw[2 * k] << 8 | raw[2 * k + 1]);
		for (n = 0; n <= 10000; n = n ? n * 10 : 1) {
			memcpy(words, city, sizeof words);
			for (k = 0; k < n; k++)
				words[rnd() % CITYPACK_WORDS] = (unsigned short)rnd();
			trip(words, argv[i]);
			tests++;
		}
	}
	printf("packtest: %d round trips exact\n", tests);
	return 0;
}
