/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Times platform/save/citypack.c on the 3DO, and checks that it packs to
 * the same bytes as the PC and unpacks to the same city. The cities and
 * the expected results are in cities.h, which savesize -h writes.
 * Results go to the debug output.
 */
#include "types.h"
#include "kernel.h"
#include "mem.h"
#include "io.h"
#include "time.h"
#include "timerutils.h"
#include "debug.h"
#include "displayutils.h"
#include "graphics.h"
#include "citypack.h"

typedef struct {
	const char *name;
	const unsigned short *words;
	int size;
	unsigned int hash;
} City;

#include "cities.h"

static CityPack cp;
static unsigned char packed[16384];
static unsigned short back[CITYPACK_WORDS];

static unsigned int
hash(const unsigned char *p, int n)
{
	unsigned int h;

	for (h = 2166136261U; n > 0; n--)
		h = (h ^ *p++) * 16777619U;
	return h;
}

static unsigned int
now(Item timer)
{
	uint32 s, us;

	GetUSecTime(timer, &s, &us);
	return s * 1000000 + us;
}

int
main(void)
{
	Item timer;
	unsigned int t0, t1, t2;
	int i, k, size, ok;

	timer = GetTimerIOReq();
	for (i = 0; i < NCITIES; i++) {
		t0 = now(timer);
		size = CityPackEncode(&cp, cities[i].words, packed,
		    (int)sizeof packed);
		t1 = now(timer);
		CityPackDecode(&cp, packed, size, back);
		t2 = now(timer);
		ok = size == cities[i].size &&
		    hash(packed, size) == cities[i].hash;
		for (k = 0; k < CITYPACK_WORDS; k++)
			if (back[k] != cities[i].words[k])
				ok = 0;
		/* kprintf takes at most three values. */
		kprintf("savetime: %s %s, %d bytes, ", cities[i].name,
		    ok ? "MATCH" : "DIFFERENT", size);
		kprintf("pack %d ms, unpack %d ms\n", (int)((t1 - t0) / 1000),
		    (int)((t2 - t1) / 1000));
	}
	kprintf("savetime: done\n");
	for (;;)
		WaitVBL(GetVBLIOReq(), 60);
	return 0;
}
