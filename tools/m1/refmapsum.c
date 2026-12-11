/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * M1: the reference's checksum of the map as loaded from a city file.
 *
 * Linked into the headless reference with -Wl,--wrap=DoSimInit. Both load
 * paths in s_fileio.c call DoSimInit straight after reading the file
 * (loadFile, s_fileio.c:303; LoadScenario, s_fileio.c:466), and nothing
 * between the read and that call writes Map. GenerateMap (s_gen.c:109)
 * calls it too. Each call prints the map's checksum and the call's
 * number, then runs the real DoSimInit.
 *
 * The checksum is 32-bit FNV-1a over Map[x][y] for x = 0..119, y = 0..99,
 * each value as 2 bytes big-endian: the canonical form (PORT_PLAN, "State
 * checksum and call log").
 */
#include <stdio.h>

#define WORLD_X 120
#define WORLD_Y 100

extern short *Map[WORLD_X];
void __real_DoSimInit(void);

static int calls;

void __wrap_DoSimInit(void)
{
  unsigned long h = 2166136261UL;
  int x, y;

  for (x = 0; x < WORLD_X; x++) {
    for (y = 0; y < WORLD_Y; y++) {
      unsigned short v = (unsigned short)Map[x][y];
      h = ((h ^ (unsigned long)(v >> 8)) * 16777619UL) & 0xffffffffUL;
      h = ((h ^ (unsigned long)(v & 0xff)) * 16777619UL) & 0xffffffffUL;
    }
  }
  calls++;
  fprintf(stderr, "mapsum %d %08lx\n", calls, h);
  __real_DoSimInit();
}
