/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Packs and unpacks city files with platform/save/citypack.c, checks
 * that they come back exactly, and prints their sizes.
 *
 *     savesize file.cty ...
 *     savesize -h file.cty ...     as a C header, for savetime.c
 *
 * Each line is the packed size, the number of decisions coded, and the
 * file.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "citypack.h"

static CityPack cp;
static int sizes[256];
static unsigned int hashes[256];

int
main(int argc, char **argv)
{
	static unsigned char raw[CITYPACK_WORDS * 2], packed[65536];
	static unsigned short words[CITYPACK_WORDS], keep[CITYPACK_WORDS];
	static unsigned short back[CITYPACK_WORDS];
	int i, k, size, header, first;
	unsigned int hash;
	FILE *f;

	header = argc > 1 && strcmp(argv[1], "-h") == 0;
	first = 1 + header;
	for (i = first; i < argc; i++) {
		f = fopen(argv[i], "rb");
		if (f == NULL || fread(raw, 1, sizeof raw, f) != sizeof raw) {
			fprintf(stderr, "savesize: cannot read %s\n", argv[i]);
			return 2;
		}
		fclose(f);
		for (k = 0; k < CITYPACK_WORDS; k++)
			words[k] = (unsigned short)(raw[2 * k] << 8 | raw[2 * k + 1]);
		memcpy(keep, words, sizeof words);
		size = CityPackEncode(&cp, words, packed, (int)sizeof packed);
		if (memcmp(keep, words, sizeof words) != 0) {
			printf("CHANGED BY ENCODING %s\n", argv[i]);
			return 1;
		}
		k = cp.decisions;
		memset(back, 0xff, sizeof back);
		CityPackDecode(&cp, packed, size, back);
		if (size > (int)sizeof packed ||
		    memcmp(words, back, sizeof words) != 0) {
			printf("ROUND TRIP FAILED %s\n", argv[i]);
			return 1;
		}
		if (!header) {
			printf("%d %d %s\n", size, k, argv[i]);
			continue;
		}
		sizes[i - first] = size;
		for (hash = 2166136261U, k = 0; k < size; k++)
			hash = (hash ^ packed[k]) * 16777619U;
		hashes[i - first] = hash;
		printf("static const unsigned short city%d[] = {", i - first);
		for (k = 0; k < CITYPACK_WORDS; k++)
			printf("%s%u,", k % 12 ? "" : "\n", words[k]);
		printf("\n};\n");
	}
	if (header) {
		printf("static const City cities[] = {\n");
		for (i = first; i < argc; i++)
			printf("{ \"%s\", city%d, %d, %uU },\n",
			    strrchr(argv[i], '/') + 1, i - first,
			    sizes[i - first], hashes[i - first]);
		printf("};\n#define NCITIES %d\n", argc - first);
	}
	return 0;
}
