/* g_ani.c: Animate Tiles, for Unix Micropolis.
 *
 * Micropolis, Unix Version.  This game was released for the Unix platform
 * in or about 1990 and has been modified for inclusion in the One Laptop
 * Per Child program.  Copyright (C) 1989 - 2007 Electronic Arts Inc.  If
 * you need assistance with this program, you may contact:
 *   http://wiki.laptop.org/go/Micropolis  or email  micropolis@laptop.org.
 * 
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or (at
 * your option) any later version.
 * 
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.  You should have received a
 * copy of the GNU General Public License along with this program.  If
 * not, see <http://www.gnu.org/licenses/>.
 * 
 *             ADDITIONAL TERMS per GNU GPL Section 7
 * 
 * No trademark or publicity rights are granted.  This license does NOT
 * give you any right, title or interest in the trademark SimCity or any
 * other Electronic Arts trademark.  You may not distribute any
 * modification of this program using the trademark SimCity or claim any
 * affliation or association with Electronic Arts Inc. or its employees.
 * 
 * Any propagation or conveyance of this program must include this
 * copyright notice and these terms.
 * 
 * If you convey this program (or any modifications of it) and assume
 * contractual liability for the program to recipients of it, you agree
 * to indemnify Electronic Arts for any liability that those contractual
 * assumptions impose on Electronic Arts.
 * 
 * You may not misrepresent the origins of this program; modified
 * versions of the program must be marked as such and not identified as
 * the original program.
 * 
 * This disclaimer supplements the one included in the General Public
 * License.  TO THE FULLEST EXTENT PERMISSIBLE UNDER APPLICABLE LAW, THIS
 * PROGRAM IS PROVIDED TO YOU "AS IS," WITH ALL FAULTS, WITHOUT WARRANTY
 * OF ANY KIND, AND YOUR USE IS AT YOUR SOLE RISK.  THE ENTIRE RISK OF
 * SATISFACTORY QUALITY AND PERFORMANCE RESIDES WITH YOU.  ELECTRONIC ARTS
 * DISCLAIMS ANY AND ALL EXPRESS, IMPLIED OR STATUTORY WARRANTIES,
 * INCLUDING IMPLIED WARRANTIES OF MERCHANTABILITY, SATISFACTORY QUALITY,
 * FITNESS FOR A PARTICULAR PURPOSE, NONINFRINGEMENT OF THIRD PARTY
 * RIGHTS, AND WARRANTIES (IF ANY) ARISING FROM A COURSE OF DEALING,
 * USAGE, OR TRADE PRACTICE.  ELECTRONIC ARTS DOES NOT WARRANT AGAINST
 * INTERFERENCE WITH YOUR ENJOYMENT OF THE PROGRAM; THAT THE PROGRAM WILL
 * MEET YOUR REQUIREMENTS; THAT OPERATION OF THE PROGRAM WILL BE
 * UNINTERRUPTED OR ERROR-FREE, OR THAT THE PROGRAM WILL BE COMPATIBLE
 * WITH THIRD PARTY SOFTWARE OR THAT ANY ERRORS IN THE PROGRAM WILL BE
 * CORRECTED.  NO ORAL OR WRITTEN ADVICE PROVIDED BY ELECTRONIC ARTS OR
 * ANY AUTHORIZED REPRESENTATIVE SHALL CREATE A WARRANTY.  SOME
 * JURISDICTIONS DO NOT ALLOW THE EXCLUSION OF OR LIMITATIONS ON IMPLIED
 * WARRANTIES OR THE LIMITATIONS ON THE APPLICABLE STATUTORY RIGHTS OF A
 * CONSUMER, SO SOME OR ALL OF THE ABOVE EXCLUSIONS AND LIMITATIONS MAY
 * NOT APPLY TO YOU.
 */
/* This file is part of a modified version of Micropolis: a port to the
 * 3DO, begun in 2026. It is translated from src/sim/g_ani.c of the original. */

#include "sim.h"
#include "animtab.h"


/* The original looks at all 12,000 tiles one by one. That took half of a
 * step, so this does the same work in another way (docs/OPTIMIZATIONS.md):
 * two tiles to a word, and eight to a test. A tile depends only on itself,
 * so the order doesn't matter, nor does the byte order of a word.
 *
 * It relies on two things. The map starts at a multiple of 4, as all memory
 * from MemAllocZero does. And the compiler must allow shorts to be read as
 * words: gcc does with -fno-strict-aliasing, and the preview disc's check
 * shows that Norcroft's code is right.
 *
 * The original's disabled tileSynch code is left out. */

#define ANIMBITS	(((unsigned int)ANIMBIT <<16) | ANIMBIT)

/* The only tiles aniTile can change: fire, traffic, and from 620 up. The
 * rest (water, trees, empty roads) it maps to themselves. */
#define CANCHANGE(t) \
	(((t) >= FIREBASE) && \
	 (((t) <= LASTFIRE) || \
	  (((t) >= LTRFBASE) && (((t) < POWERBASE) || ((t) >= LASTIND)))))

/* Step both tiles of a word. XOR changes the tile and keeps its flags. */
#define ANIMATE2(word) \
	two = (word); \
	if (two & ANIMBIT) { \
	  tile = two & LOMASK; \
	  if (CANCHANGE(tile)) { \
	    two ^= tile ^ aniTile[tile]; \
	    (word) = two; \
	  } \
	} \
	if (two & ((unsigned int)ANIMBIT <<16)) { \
	  tile = (two >>16) & LOMASK; \
	  if (CANCHANGE(tile)) \
	    (word) = two ^ ((tile ^ aniTile[tile]) <<16); \
	}

#define ANIMATE8(p) \
	if (((p)[0] | (p)[1] | (p)[2] | (p)[3]) & animbits) { \
	  ANIMATE2((p)[0]) \
	  ANIMATE2((p)[1]) \
	  ANIMATE2((p)[2]) \
	  ANIMATE2((p)[3]) \
	}

/* The map must be a whole number of rounds of 16 tiles. */
typedef char check_map_is_whole_rounds[(WORLD_X * WORLD_Y) % 16 == 0 ? 1 : -1];


/* comefrom: moveWorld doEditWindow scoreDoer doMapInFront graphDoer */
/* from g_ani.c: animateTiles */
void
animateTiles(void)
{
  unsigned int two, tile;
  unsigned int *p, *end;
  const unsigned int animbits = ANIMBITS;

  /* Animate whole world */
  p = (unsigned int *)&(Map[0][0]);
  end = p + (WORLD_X * WORLD_Y) / 2;

  for (; p < end; p += 8) {
    ANIMATE8(p)
    ANIMATE8(p + 4)
  }
}
