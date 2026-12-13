/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Lossless compressor for city files (docs/SAVE_SIZES.md).
 *
 * The input is the original's 27,120-byte city file as 13,560 16-bit
 * words: six histories of 240, 120 miscellaneous words, then the map,
 * column by column. Any words round-trip exactly, not only valid cities.
 */
#ifndef CITYPACK_H
#define CITYPACK_H

#define CITYPACK_WORDS 13560
#define CITYPACK_GUESSES 2048
#define CITYPACK_CHANCES 6144

/* Working memory for either direction. The caller owns it. */
typedef struct {
	/* The learned chance of each decision: the chance of a 1 in the
	 * high 22 bits, how often it was used in the low 10. */
	unsigned int chance[CITYPACK_CHANCES];
	/* The tile last seen between these neighbours, and how often that
	 * was right, in the high 6 bits. */
	unsigned short guess[CITYPACK_GUESSES];
	/* For each tile number: the flags it last had, and fixed facts
	 * about it, filled in by the packer. */
	unsigned char flags[1024];
	unsigned char kind[1024];
	unsigned char moves[1024];
	unsigned short still[1024];
	unsigned char toRight[1024];
	unsigned char toBelow[1024];
	unsigned char hit[100];
	unsigned char *buf;
	int size, pos, decode;
	unsigned int lo, hi, code;
	int decisions;
} CityPack;

/* Returns the packed size, which can be more than size: then nothing
 * past out[size - 1] was written and the result is not usable.
 * Writes each word back as it was, so words must be writable. */
int CityPackEncode(CityPack *cp, unsigned short *words,
                   unsigned char *out, int size);

/* Reads at most size packed bytes. Never reads or writes out of bounds,
 * whatever the bytes are; the caller checks them with its own checksum. */
void CityPackDecode(CityPack *cp, const unsigned char *in, int size,
                    unsigned short *words);

#endif
