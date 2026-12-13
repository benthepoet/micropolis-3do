/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Part of a modified version of Micropolis: a port to the 3DO, begun in
 * 2026. EA's additional terms apply: ref/micropolis-activity/README.
 *
 * What the core needs from the platform: the seams of
 * docs/FUNCTION_MAP.md. Whoever links the core provides these. */
#ifndef PLATFORM_API_H
#define PLATFORM_API_H

/* Stands in for the clock when the random-number generator is seeded:
 * the script's seed in a test, a varying number in play. */
int SeedValue(void);

#endif
