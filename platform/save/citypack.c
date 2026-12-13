/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Lossless compressor for city files. See citypack.h and
 * docs/SAVE_SIZES.md.
 *
 * Every tile is guessed from its neighbours, its building and what was
 * seen before, and one yes/no decision says whether the whole guess,
 * flags and power included, was right. Only wrong guesses are spelled
 * out. An arithmetic coder stores the decisions, so a guess that is
 * nearly always right costs a small part of a bit. The decoder makes the
 * same guesses, so nothing else is stored.
 *
 * One routine, pass(), both encodes and decodes: Bit() returns the bit
 * it was given, or the one it read.
 *
 * All arithmetic is on 32-bit integers, so the PC and the 3DO give the
 * same bytes.
 */
#include "citypack.h"

typedef char check_int_is_32_bits[(sizeof(int) == 4) ? 1 : -1];
typedef char check_short_is_16_bits[(sizeof(short) == 2) ? 1 : -1];

#define WORLDX 120
#define WORLDY 100
#define HISTWORDS 240
#define MISCWORDS 120
#define LOMASK 1023

/* ---- Decisions ---- */

/* Where each kind of decision keeps its chances. */
enum {
	C_WHOLE = 0,		/* the whole guess was right */
	C_TILE = C_WHOLE + 1024,	/* the tile was */
	C_KIND = C_TILE + 256,	/* the tile's number, high half */
	C_LOW = C_KIND + 512,	/* and low half */
	C_LAND = C_LOW + 1024,	/* the same for tiles 0 to 95 */
	C_TRAFFIC = C_LAND + 1536,
	C_FRAME = C_TRAFFIC + 256,
	C_USUAL = C_FRAME + 256,
	C_FLAGS = C_USUAL + 64,
	C_POWER = C_FLAGS + 64,
	C_LENGTH = C_POWER + 64,
	C_SIGN = C_LENGTH + 640,
	C_DIGIT = C_SIGN + 32,
	C_END = C_DIGIT + 256
};
typedef char check_chances_fit[(C_END <= CITYPACK_CHANCES) ? 1 : -1];

/* How far a chance moves on its n-th use: 65536 / (n + 1.6). */
static const unsigned short rateTab[] = {
	40960, 25206, 18204, 14247, 11703, 9930, 8623, 7620, 6827, 6183,
	5650, 5201, 4819, 4489, 4201, 3948, 3724, 3524, 3344, 3182, 3034,
	2900, 2777, 2664, 2560
};
#define NRATE ((int)(sizeof rateTab / sizeof rateTab[0]))

static void
put(CityPack *cp, unsigned int byte)
{
	if (cp->pos < cp->size)
		cp->buf[cp->pos] = (unsigned char)byte;
	cp->pos++;
}

/* One decision, with the chances kept in slot. */
static int
Bit(CityPack *cp, int slot, int bit)
{
	unsigned int c, p, n, mid;

	cp->decisions++;
	c = cp->chance[slot];
	p = c >> 16;
	/* The chance of a 1 in 65536ths, never 0 or 65536. */
	if (p < 24)
		p = 24;
	else if (p > 65512)
		p = 65512;
	mid = cp->lo + ((cp->hi - cp->lo) >> 16) * p;
	if (cp->decode)
		bit = cp->code <= mid;
	n = c & 1023;
	if (bit) {
		cp->hi = mid;
		c += ((0xffffffffU - c) >> 16) * rateTab[n];
	} else {
		cp->lo = mid + 1;
		c -= (c >> 16) * rateTab[n];
	}
	if (n < NRATE - 1)
		n++;
	cp->chance[slot] = (c & ~1023U) | n;
	while (((cp->lo ^ cp->hi) & 0xff000000U) == 0) {
		if (cp->decode) {
			cp->code <<= 8;
			if (cp->pos < cp->size)
				cp->code |= cp->buf[cp->pos];
			cp->pos++;
		} else
			put(cp, cp->hi >> 24);
		cp->lo <<= 8;
		cp->hi = (cp->hi << 8) | 255;
	}
	return bit;
}

/* A number of the given length, high bit first, in 1 << bits slots. */
static int
number(CityPack *cp, int slot, int bits, int v)
{
	int node, end;

	end = 1 << bits;
	for (node = 1; node < end; ) {
		bits--;
		node = node * 2 + Bit(cp, slot + node, (v >> bits) & 1);
	}
	return node - end;
}

/* ---- Tiles ---- */

/* Buildings: first tile, last tile, width. Tiles run row by row. */
static const short building[][3] = {
	{ 240, 248, 3 }, { 261, 692, 3 }, { 693, 708, 4 }, { 709, 744, 6 },
	{ 745, 760, 4 }, { 761, 778, 3 }, { 779, 826, 4 }
};
#define NBUILDING ((int)(sizeof building / sizeof building[0]))

/* Animated tiles: first frame, and the building tile they stand in for. */
static const short animated[][3] = {
	{ 832, 839, 711 }, { 852, 859, 620 }, { 884, 887, 641 },
	{ 888, 891, 644 }, { 892, 895, 649 }, { 896, 899, 650 },
	{ 900, 903, 676 }, { 904, 907, 677 }, { 908, 911, 686 },
	{ 912, 915, 689 }, { 916, 919, 747 }, { 920, 923, 748 },
	{ 924, 927, 751 }, { 928, 931, 752 }, { 952, 955, 820 }
};
#define NANIMATED ((int)(sizeof animated / sizeof animated[0]))

/* A coarse kind of still tile, for contexts. */
static int
kind(int t)
{
	if (t == 0) return 0;
	if (t <= 4) return 1;
	if (t <= 20) return 2;
	if (t <= 36) return 3;
	if (t <= 43) return 4;
	if (t <= 63) return 5;
	if (t <= 207) return 6;
	if (t <= 223) return 7;
	if (t <= 239) return 8;
	if (t <= 248) return 9;
	if (t <= 260) return 10;
	if (t <= 422) return 11;
	if (t <= 611) return 12;
	if (t <= 692) return 13;
	if (t <= 826) return 14;
	return 15;
}

/* The flags a tile usually has (bits 10 to 14), as measured over the
 * test cities. After its first use, a tile's last flags are used. */
static int
usualFlags(int t, int s, int at, int w)
{
	if (s < 5) return 0;
	if (s < 21) return 4;
	if (s < 44) return 12;
	if (s < 48) return 4;
	if (s < 56) return 0;
	if (s < 64) return 2;
	if (s < 208) {
		at = s & 15;
		w = (at < 2 || at == 15) ? 4 : (at == 13 || at == 14) ? 28 : 12;
		return w | (t >= 80 ? 2 : 0);
	}
	if (s < 210) return 20;
	if (s < 224) return 28;
	if (s < 226) return 4;
	if (s < 240) return 12;
	if (s < 261) return s == 244 ? 29 : 28;
	if (s >= 827) return 12 | (s >= 840 && s < 948 ? 2 : 0);
	if (at == 10)
		return w == 3 && s < 761 ? 29 : 25;
	return 24 | (t >= 832 ? 2 : 0);
}

static void
start(CityPack *cp, unsigned char *buf, int size, int decode)
{
	int i, k, t, s, w, at;

	for (i = 0; i < CITYPACK_CHANCES; i++)
		cp->chance[i] = 0x80000000U;
	/* A whole guess starts out likely. */
	for (i = C_WHOLE; i < C_TILE; i++)
		cp->chance[i] = 0xC0000000U;
	for (i = 0; i < CITYPACK_GUESSES; i++)
		cp->guess[i] = 0;
	for (i = 0; i < WORLDY; i++)
		cp->hit[i] = 1;
	for (t = 0; t < 1024; t++) {
		/* The tile without its animation or traffic. */
		s = t;
		if (t >= 80 && t < 208)
			s = 64 + (t & 15);
		for (i = 0; i < NANIMATED; i++)
			if (t >= animated[i][0] && t <= animated[i][1])
				s = animated[i][2];
		cp->still[t] = (unsigned short)s;
		cp->kind[t] = (unsigned char)kind(s);
		/* What to add for the next tile of the building, or 0. */
		cp->toRight[t] = 0;
		cp->toBelow[t] = 0;
		at = w = 0;
		for (i = 0; i < NBUILDING; i++)
			if (s >= building[i][0] && s <= building[i][1]) {
				w = building[i][2];
				k = (s - building[i][0]) % (w * w);
				at = 1 + k % w + 8 * (k / w);
				if (k % w < w - 1)
					cp->toRight[t] = 1;
				if (k / w < w - 1)
					cp->toBelow[t] = (unsigned char)w;
			}
		cp->flags[t] = (unsigned char)usualFlags(t, s, at, w);
		cp->moves[t] = 0;
	}
	for (i = 0; i < NANIMATED; i++)
		cp->moves[animated[i][2]] = (unsigned char)(i + 1);
	cp->buf = buf;
	cp->size = size;
	cp->pos = 0;
	cp->decode = decode;
	cp->lo = 0;
	cp->hi = 0xffffffffU;
	cp->code = 0;
	cp->decisions = 0;
	if (decode)
		for (i = 0; i < 4; i++) {
			cp->code <<= 8;
			if (cp->pos < size)
				cp->code |= buf[cp->pos];
			cp->pos++;
		}
}

static void
finish(CityPack *cp)
{
	/* Enough to land between lo and hi; the decoder reads zeros after
	 * the end. */
	if (cp->lo != 0)
		put(cp, (cp->lo >> 24) + 1);
}

static void
map(CityPack *cp, unsigned short *m)
{
	int x, y, word, whole, recent, same, at;
	int wr, nr, sr, w, n, s, g, t, real, conf;
	int traffic, frame, flags, power, wantT, wantWord;
	unsigned int h;
	unsigned short *slot;

	frame = 0;
	recent = 1;
	for (x = 0; x < WORLDX; x++)
		for (y = 0; y < WORLDY; y++, m++) {
			wr = x ? m[-WORLDY] : 0;
			nr = y ? m[-1] : 0;
			sr = x && y < WORLDY - 1 ? m[1 - WORLDY] : 0;
			w = cp->still[wr & LOMASK];
			n = cp->still[nr & LOMASK];

			/* Guess the tile: the building's next one, or the one
			 * last seen between these neighbours. */
			slot = 0;
			if (cp->toRight[w]) {
				g = w + 1;
				conf = 4;
			} else if (cp->toBelow[n]) {
				g = n + cp->toBelow[n];
				conf = 5;
			} else {
				h = ((unsigned int)w * 1024 + (unsigned int)n) *
				    0x9E3779B1U;
				h = (h ^ cp->still[sr & LOMASK]) * 0x85EBCA6BU;
				slot = &cp->guess[h >> 21];
				g = *slot & LOMASK;
				conf = *slot >> 10;
			}

			/* Guess the traffic or animation frame. */
			wantT = g;
			traffic = 0;
			if (g >= 64 && g < 80) {
				if (n >= 64 && n < 80)
					traffic = (nr & LOMASK) >> 4;
				else if (w >= 64 && w < 80)
					traffic = (wr & LOMASK) >> 4;
				else
					traffic = 4;
				wantT = traffic * 16 + (g & 15);
			} else if (cp->moves[g] && frame) {
				at = cp->moves[g] - 1;
				wantT = animated[at][0] + ((frame - 1) &
				    (animated[at][1] - animated[at][0]));
			}
			flags = cp->flags[wantT];
			power = 0;
			if (flags & 16)
				power = (wr & 0x4000) ? wr >> 15 :
				    (nr & 0x4000) ? nr >> 15 : 1;
			wantWord = power << 15 | flags << 10 | wantT;

			at = C_WHOLE + (((conf * 16 + cp->kind[g]) * 2 + recent) * 2
			    + cp->hit[y]) * 2 + (x > 0 && y < WORLDY - 1 ?
			    cp->hit[y + 1] : 1);
			whole = Bit(cp, at, m[0] == wantWord);
			recent = whole;
			cp->hit[y] = (unsigned char)whole;
			if (whole) {
				m[0] = (unsigned short)wantWord;
				if (slot && conf < 3)
					*slot = (unsigned short)(*slot + 1024);
				continue;
			}

			/* Spell it out. */
			word = m[0];
			real = word & LOMASK;
			s = cp->still[real];
			same = Bit(cp, C_TILE + conf * 16 + cp->kind[g], s == g);
			if (same)
				s = g;
			else {
				at = number(cp, C_KIND + cp->kind[w] * 32, 5, s >> 5);
				s = at * 32 + number(cp, at < 3 ?
				    C_LAND + (at * 16 + cp->kind[w]) * 32 :
				    C_LOW + at * 32, 5, s & 31);
			}
			if (slot) {
				if (s == g) {
					if (conf < 3)
						*slot = (unsigned short)(*slot + 1024);
				} else
					*slot = (unsigned short)s;
			}

			t = s;
			if (s >= 64 && s < 80) {
				at = number(cp, C_TRAFFIC + traffic * 16, 4, real >> 4);
				t = at * 16 + (s & 15);
			} else if (cp->moves[s]) {
				at = cp->moves[s] - 1;
				frame = number(cp, C_FRAME + frame * 16, 4,
				    real == s ? 0 : real - animated[at][0] + 1);
				if (frame)
					t = (animated[at][0] + frame - 1) & LOMASK;
			}

			at = word >> 10 & 31;
			flags = cp->flags[t];
			if (!Bit(cp, C_USUAL + cp->kind[t] * 2 + same, at == flags))
				flags = number(cp, C_FLAGS, 5, at);
			cp->flags[t] = (unsigned char)flags;
			power = (flags >> 4) * 4 + (wr >> 15) * 2 + (nr >> 15);
			power = Bit(cp, C_POWER + same * 8 + power, word >> 15);
			m[0] = (unsigned short)(power << 15 | flags << 10 | t);
		}
}

/* ---- Histories and miscellaneous ---- */

/* A 16-bit difference: its length, sign and digits. */
static int
difference(CityPack *cp, int group, int last, int v)
{
	int neg, len, i, rest;

	v = (v & 0xffff) ^ 0x8000;
	v -= 0x8000;
	neg = v < 0;
	if (neg)
		v = -v;
	for (len = 0; v >> len; len++)
		;
	len = number(cp, C_LENGTH + (group * 5 + last) * 32, 5, len);
	if (len == 0)
		return 0;
	neg = Bit(cp, C_SIGN + group, neg);
	rest = 1;
	for (i = len - 2; i >= 0; i--)
		rest = (rest * 2 + Bit(cp, C_DIGIT + (len & 15) * 16 + (i & 15),
		    (v >> i) & 1)) & 0xffff;
	return neg ? -rest : rest;
}

static int
grade(int d)
{
	if (d < 0)
		d = -d;
	return d == 0 ? 0 : d < 3 ? 1 : d < 8 ? 2 : d < 24 ? 3 : 4;
}

static void
histories(CityPack *cp, unsigned short *m)
{
	int h, i, d, prev;

	for (h = 0; h < 6; h++) {
		d = 0;
		prev = 0;
		for (i = 0; i < HISTWORDS; i++, m++) {
			d = difference(cp, h == 5 ? 2 : h > 2, grade(d), m[0] - prev);
			m[0] = (unsigned short)(prev + d);
			prev = m[0];
		}
	}
	for (i = 0; i < MISCWORDS; i++, m++)
		m[0] = (unsigned short)difference(cp, 3, i && m[-1] ? 1 : 0, m[0]);
}

static void
pass(CityPack *cp, unsigned short *words)
{
	map(cp, words + 6 * HISTWORDS + MISCWORDS);
	histories(cp, words);
}

int
CityPackEncode(CityPack *cp, const unsigned short *words,
               unsigned char *out, int size)
{
	start(cp, out, size, 0);
	/* Encoding writes back each word it is given, unchanged. */
	pass(cp, (unsigned short *)words);
	finish(cp);
	return cp->pos;
}

void
CityPackDecode(CityPack *cp, const unsigned char *in, int size,
               unsigned short *words)
{
	start(cp, (unsigned char *)in, size, 1);
	pass(cp, words);
}
