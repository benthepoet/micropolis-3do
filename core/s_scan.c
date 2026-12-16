/* s_scan.c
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
 * 3DO, begun in 2026. It is translated from src/sim/s_scan.c of the original. */

#include <string.h>

#include "sim.h"


/* Map Updates */


short NewMap;
short NewMapFlags[NMAPS];
short CCx, CCy, CCx2, CCy2;
short PolMaxX, PolMaxY;
short CrimeMaxX, CrimeMaxY;
QUAD DonDither = 0;


/* comefrom: Simulate SpecialInit */
/* from s_scan.c: FireAnalysis */
/* Make firerate map from firestation map  */
void
FireAnalysis(void)
{
  register int x, y;

  SmoothFSMap();
  SmoothFSMap();
  SmoothFSMap();
  for (x = 0; x < SmX; x++)
    for (y = 0; y < SmY; y++)
      FireRate[x][y] = FireStMap[x][y];

  NewMapFlags[DYMAP] = NewMapFlags[FIMAP] = 1;
}


/* Not from the original: for PopDenScan and PTLScan (docs/OPTIMIZATIONS.md).
 * Both read the map two tiles to a word. The map starts at a multiple of 4,
 * as all memory from MemAllocZero does, and each column has an even number
 * of tiles; so do the byte overlays have a multiple of 4 bytes. The
 * compiler must allow shorts to be read as words (as in animateTiles). */
#define ZONEBITS	(((unsigned int)ZONEBIT <<16) | ZONEBIT)
typedef char check_columns_even[(WORLD_Y % 2) == 0 ? 1 : -1];
typedef char check_overlay_words[((HWLDX * HWLDY) % 4) == 0 ? 1 : -1];

/* One tile of PTLScan's place: what its loop and GetPValue do, in line. */
#define PTL_TILE(t) \
  loc = (t) & LOMASK; \
  if (loc) { \
    if (loc < RUBBLE) \
      terrain++; \
    else { \
      if (loc >= ROADBASE) \
	LVflag++; \
      if (loc < POWERBASE) { \
	if (loc >= HTRFBASE) Plevel += 75; \
	else if (loc >= LTRFBASE) Plevel += 50; \
	else if (loc < ROADBASE) { \
	  if (loc > FIREBASE) Plevel += 90; \
	  else if (loc >= RADTILE) Plevel += 255; \
	} \
      } else if (loc > LASTIND) { \
	if (loc < PORTBASE) Plevel += 50; \
	else if (loc <= LASTPOWERPLANT) Plevel += 100; \
      } \
    } \
  }

/* comefrom: Simulate SpecialInit */
/* from s_scan.c: PopDenScan */
/* Not line for line: optimised (docs/OPTIMIZATIONS.md). The map is read
 * two tiles to a word, and a pair is looked at tile by tile, in the
 * original's order, only when one of them is a zone. PopDensity is written
 * four bytes to a word. */
/*  sets: PopDensity, , , ComRate  */
void
PopDenScan(void)
{
  QUAD Xtot, Ytot, Ztot;
  register short z;
  register int x, y, n;
  register const unsigned int *p, *end;
  register const unsigned int zonebits = ZONEBITS;
  const unsigned int *col;
  const short *pair;
  const unsigned int *from;
  unsigned int *to;

  ClrTemArray();
  Xtot = 0;
  Ytot = 0;
  Ztot = 0;
  p = (const unsigned int *)&(Map[0][0]);
  for (x = 0; x < WORLD_X; x++) {
    col = p;
    end = p + (WORLD_Y / 2);
    do {
      if (*p++ & zonebits) {
	pair = (const short *)(p - 1);
	y = (int)(pair - (const short *)col);
	for (n = 0; n < 2; n++) {
	  z = pair[n];
	  if (z & ZONEBIT) {
	    z = z & LOMASK;
	    SMapX = x;
	    SMapY = y + n;
	    z = GetPDen(z) <<3;
	    if (z > 254)
	      z = 254;
	    tem[x >>1][(y + n) >>1] = z;
	    Xtot += x;
	    Ytot += y + n;
	    Ztot++;
	  }
	}
      }
    } while (p != end);
  }
  DoSmooth();			/* T1 -> T2 */
  DoSmooth2();			/* T2 -> T1 */
  DoSmooth();			/* T1 -> T2 */

  /* PopDensity = tem2 <<1, byte by byte: the mask drops each byte's top
   * bit, which the shift moved into the next byte. */
  from = (const unsigned int *)tem2[0];
  to = (unsigned int *)PopDensity[0];
  for (n = (HWLDX * HWLDY) / 4; n; n--)
    *to++ = (*from++ <<1) & 0xFEFEFEFEU;

  DistIntMarket();		/* set ComRate w/ (/ComMap) */

  if (Ztot) {			/* Find Center of Mass for City */
    CCx = Xtot / Ztot;
    CCy = Ytot / Ztot;
  } else {
    CCx = HWLDX;		/* if pop=0 center of Map is CC */
    CCy = HWLDY;
  }
  CCx2 = CCx >>1;
  CCy2 = CCy >>1;
  NewMapFlags[DYMAP] = NewMapFlags[PDMAP] = NewMapFlags[RGMAP] = 1;
}


/* comefrom: PopDenScan */
/* from s_scan.c: GetPDen */
int
GetPDen(int Ch9)
{
  register int pop;

  if (Ch9 == FREEZ) {
    pop = DoFreePop();	/* the original passes Ch9, which is not used */
    return (pop);
  }
  if (Ch9 < COMBASE) {
    pop = RZPop(Ch9);
    return (pop);
  }
  if (Ch9 < INDBASE) {
    pop = (CZPop(Ch9) <<3);
    return (pop);
  }
  if (Ch9 < PORTBASE) {
    pop = (IZPop(Ch9) <<3);
    return (pop);
  }
  return (0);
}


/* comefrom: Simulate SpecialInit */
/* from s_scan.c: PTLScan */
/* Not line for line: optimised (docs/OPTIMIZATIONS.md). The four tiles of
 * each place are read two to a word, and GetPValue and GetDisCC are worked
 * out in place. The second loop, with its Rand16, is the original's,
 * walked in the same order. */
/* Does pollution, terrain, land value   */
void
PTLScan(void)
{
  QUAD ptot, LVtot;
  register int x, y, z, dis;
  int Plevel, LVflag, loc, pnum, LVnum, pmax;
  register unsigned int w, v;
  register const unsigned int *a, *b;
  int xdis, ydis, terrain;
  Byte *Tcol, *Pcol, *Ccol, *Lcol, *Qcol;
  const Byte *Mcol;

  memset(Qtem[0], 0, QWX * QWY);
  LVtot = 0;
  LVnum = 0;
  for (x = 0; x < HWLDX; x++) {
    a = (const unsigned int *)Map[x <<1];
    b = a + (WORLD_Y / 2);
    Tcol = tem[x];
    Pcol = PollutionMem[x];
    Ccol = CrimeMem[x];
    Lcol = LandValueMem[x];
    Mcol = TerrainMem[x >>1];
    Qcol = Qtem[x >>1];
    if (x > CCx2)
      xdis = x - CCx2;
    else
      xdis = CCx2 - x;
    for (y = 0; y < HWLDY; y++) {
      w = *a++;
      v = *b++;
      Plevel = 0;
      LVflag = 0;
      terrain = 0;
      PTL_TILE(w)
      PTL_TILE(w >>16)
      PTL_TILE(v)
      PTL_TILE(v >>16)
      if (terrain)			/* inc terrainMem */
	Qcol[y >>1] += (unsigned char)(15 * terrain);
      if (Plevel > 255)
	Plevel = 255;
      Tcol[y] = Plevel;
      if (LVflag) {			/* LandValue Equation */
	if (y > CCy2)
	  ydis = y - CCy2;
	else
	  ydis = CCy2 - y;
	z = xdis + ydis;
	if (z > 32)
	  z = 32;
	dis = 34 - z;
	dis = dis <<2;
	dis += (Mcol[y >>1] );
	dis -= (Pcol[y]);
	if (Ccol[y] > 190) dis -= 20;
	if (dis > 250) dis = 250;
	if (dis < 1) dis = 1;
	Lcol[y] = dis;
	LVtot += dis;
	LVnum++;
      } else
	Lcol[y] = 0;
    }
  }

  if (LVnum)
    LVAverage = LVtot / LVnum;
  else
    LVAverage = 0;

  DoSmooth();
  DoSmooth2();
  pmax = 0;
  pnum = 0;
  ptot = 0;
  for (x = 0; x < HWLDX; x++) {
    Tcol = tem[x];
    Pcol = PollutionMem[x];
    for (y = 0; y < HWLDY; y++)  {
      z = Tcol[y];
      Pcol[y] = z;
      if (z) {				/*  get pollute average  */
	pnum++;
	ptot += z;
	/* find max pol for monster  */
	if ((z > pmax) ||
	    ((z == pmax) && (!(Rand16() & 3)))) {
	  pmax = z;
	  PolMaxX = x <<1;
	  PolMaxY = y <<1;
	}
      }
    }
  }
  if (pnum)
    PolluteAverage = ptot / pnum;
  else
    PolluteAverage = 0;

  SmoothTerrain();

  NewMapFlags[DYMAP] = NewMapFlags[PLMAP] = NewMapFlags[LVMAP] = 1;
}


/* comefrom: PTLScan */
/* from s_scan.c: GetPValue */
/* The optimised PTLScan does this in place (PTL_TILE), so nothing in the
 * port calls it now. It stays as the original, and is compared. */
int
GetPValue(int loc)
{
  if (loc < POWERBASE) {
    if (loc >= HTRFBASE) return (/* 25 */ 75);	/* heavy traf  */
    if (loc >= LTRFBASE) return (/* 10 */ 50);	/* light traf  */
    if (loc <  ROADBASE) {
      if (loc > FIREBASE) return (/* 60 */ 90);
      /* XXX: Why negative pollution from radiation? */
      if (loc >= RADTILE) return (/* -40 */ 255);	/* radioactivity  */
    }
    return (0);
  }
  if (loc <= LASTIND) return (0);
  if (loc < PORTBASE) return (50);	/* Ind  */
  if (loc <= LASTPOWERPLANT) return (/* 60 */ 100);	/* prt, aprt, cpp */
  return (0);
}


/* comefrom: PTLScan DistIntMarket */
/* from s_scan.c: GetDisCC */
int
GetDisCC(int x, int y)
{
  short xdis, ydis, z;

  if (x > CCx2)
    xdis = x - CCx2;
  else
    xdis = CCx2 - x;

  if (y > CCy2)
    ydis = y - CCy2;
  else
    ydis = CCy2 - y;

  z = (xdis + ydis);
  if (z > 32)
    return (32);
  else
    return (z);
}


/* comefrom: Simulate SpecialInit */
/* from s_scan.c: CrimeScan */
void
CrimeScan(void)
{
  short numz;
  QUAD totz;
  register short x, y, z;
  short cmax;

  SmoothPSMap();
  SmoothPSMap();
  SmoothPSMap();
  totz = 0;
  numz = 0;
  cmax = 0;
  for (x = 0; x < HWLDX; x++)
    for (y = 0; y < HWLDY; y++) {
      if ((z = LandValueMem[x][y])) {
	++numz;
	z = 128 - z;
	z += PopDensity[x][y];
	if (z > 300) z = 300;
	z -= PoliceMap[x >>2][y >>2];
	if (z > 250) z = 250;
	if (z < 0) z = 0;
	CrimeMem[x][y] = z;
	totz += z;
	if ((z > cmax) ||
	    ((z == cmax) && (!(Rand16() & 3)))) {
	  cmax = z;
	  CrimeMaxX = x <<1;
	  CrimeMaxY = y <<1;
	}
      } else {
	CrimeMem[x][y] = 0;
      }
    }
  if (numz)
    CrimeAverage = totz / numz;
  else
    CrimeAverage = 0;
  for (x = 0; x < SmX; x++)
    for (y = 0; y < SmY; y++)
      PoliceMapEffect[x][y] = PoliceMap[x][y];
  NewMapFlags[DYMAP] = NewMapFlags[CRMAP] = NewMapFlags[POMAP] = 1;
}


/* Not from the original: macros for the optimised passes below
 * (docs/OPTIMIZATIONS.md). Each array is one block of columns, column x at
 * x * h (initMapArrays). */

/* The sum of the four neighbours of the byte at s, in column x and row y of
 * a block of w columns of h bytes. A neighbour off the edge counts 0, as in
 * the original. */
#define NEIGHBOURS(s, x, y, w, h) \
  ((((x) > 0) ? (s)[-(h)] : 0) + \
   (((x) < ((w) - 1)) ? (s)[(h)] : 0) + \
   (((y) > 0) ? (s)[-1] : 0) + \
   (((y) < ((h) - 1)) ? (s)[1] : 0))

/* One byte of DoSmooth's and DoSmooth2's pass with no dithering: q from the
 * sum of p's neighbours, z. It is used at the edges, where at most four bytes
 * are added, so the limit of 255 never acts; it is kept as in the original. */
#define SMOOTH_HALF_ONE(q, p, z) \
  do { \
    (z) = ((z) + *(p)) >>2; \
    if ((z) > 255) (z) = 255; \
    *(q) = (Byte)(z); \
  } while (0)

/* DoSmooth's and DoSmooth2's pass with no dithering, from the block src into
 * the block dst. The columns and rows at the edges use NEIGHBOURS. Inside, a
 * column is walked with a pointer, keeping the bytes above and at the place
 * from the step before. */
#define SMOOTH_HALF(src, dst) \
  do { \
    register const Byte *p; \
    register Byte *q; \
    register int z, a, b, c, n; \
    int x, y; \
    \
    for (x = 0; x < HWLDX; x++) { \
      p = (src) + (x * HWLDY); \
      q = (dst) + (x * HWLDY); \
      if ((x == 0) || (x == (HWLDX - 1))) { \
	for (y = 0; y < HWLDY; y++) { \
	  z = NEIGHBOURS(p, x, y, HWLDX, HWLDY); \
	  SMOOTH_HALF_ONE(q, p, z); \
	  p++; \
	  q++; \
	} \
	continue; \
      } \
      z = NEIGHBOURS(p, x, 0, HWLDX, HWLDY); \
      SMOOTH_HALF_ONE(q, p, z); \
      a = p[0]; \
      b = p[1]; \
      p++; \
      q++; \
      for (n = HWLDY - 2; n; n--) { \
	c = p[1]; \
	z = (a + b + c + p[-HWLDY] + p[HWLDY]) >>2; \
	if (z > 255) z = 255; \
	*q = (Byte)z; \
	a = b; \
	b = c; \
	p++; \
	q++; \
      } \
      z = NEIGHBOURS(p, x, HWLDY - 1, HWLDX, HWLDY); \
      SMOOTH_HALF_ONE(q, p, z); \
    } \
  } while (0)

/* comefrom: PTLScan */
/* from s_scan.c: SmoothTerrain */
/* Not line for line: optimised (docs/OPTIMIZATIONS.md) when not dithering.
 * The dithering passes are the original's. */
void
SmoothTerrain(void)
{
  if (DonDither & 1) {
    register int x, y = 0, z = 0, dir = 1;

    for (x = 0; x < QWX; x++) {
      for (; y != QWY && y != -1; y += dir) {
	z += Qtem[(x == 0) ? x : (x - 1)][y] +
	     Qtem[(x == (QWX - 1)) ? x : (x + 1)][y] +
	     Qtem[x][(y == 0) ? (0) : (y - 1)] +
	     Qtem[x][(y == (QWY - 1)) ? y : (y + 1)] +
	     (Qtem[x][y] <<2);
	TerrainMem[x][y] = (unsigned char)(((unsigned)z) >>3);
	z &= 0x7;
      }
      dir = -dir;
      y += dir;
    }
  } else {
    /* Optimised: Qtem and TerrainMem walked with pointers. */
    register const Byte *p;
    register Byte *q;
    register int z, a, b, c, n;
    int x, y;

    for (x = 0; x < QWX; x++) {
      p = Qtem[0] + (x * QWY);
      q = TerrainMem[0] + (x * QWY);
      if ((x == 0) || (x == (QWX - 1))) {
	for (y = 0; y < QWY; y++) {
	  z = NEIGHBOURS(p, x, y, QWX, QWY);
	  *q = (unsigned char)((z >>2) + *p) >>1;
	  p++;
	  q++;
	}
	continue;
      }
      z = NEIGHBOURS(p, x, 0, QWX, QWY);
      *q = (unsigned char)((z >>2) + *p) >>1;
      a = p[0];
      b = p[1];
      p++;
      q++;
      for (n = QWY - 2; n; n--) {
	c = p[1];
	z = a + c + p[-QWY] + p[QWY];
	*q = (unsigned char)((z >>2) + b) >>1;
	a = b;
	b = c;
	p++;
	q++;
      }
      z = NEIGHBOURS(p, x, QWY - 1, QWX, QWY);
      *q = (unsigned char)((z >>2) + *p) >>1;
    }
  }
}

/* comefrom: PopDenScan */
/* from s_scan.c: DoSmooth */
/* Not line for line: optimised (docs/OPTIMIZATIONS.md) when not dithering.
 * The dithering passes are the original's. */
/* smooths data in tem[x][y] into tem2[x][y]  */
void
DoSmooth(void)
{
  if (DonDither & 2) {
    register int x, y = 0, z = 0, dir = 1;

    for (x = 0; x < HWLDX; x++) {
      for (; y != HWLDY && y != -1; y += dir) {
/*
	z += tem[(x == 0) ? x : (x - 1)][y] +
	     tem[(x == (HWLDX - 1)) ? x : (x + 1)][y] +
	     tem[x][(y == 0) ? (0) : (y - 1)] +
	     tem[x][(y == (HWLDY - 1)) ? y : (y + 1)] +
	     tem[x][y];
	tem2[x][y] = (unsigned char)(((unsigned int)z) >>2);
	z &= 0x3;
*/
	z += tem[(x == 0) ? x : (x - 1)][y] +
	     tem[(x == (HWLDX - 1)) ? x : (x + 1)][y] +
	     tem[x][(y == 0) ? (0) : (y - 1)] +
	     tem[x][(y == (HWLDY - 1)) ? y : (y + 1)] +
	     tem[x][y];
	tem2[x][y] = (unsigned char)(((unsigned int)z) >>2);
	z &= 3;
      }
      dir = -dir;
      y += dir;
    }
  } else {
    SMOOTH_HALF(tem[0], tem2[0]);	/* optimised */
  }
}


/* comefrom: PopDenScan */
/* from s_scan.c: DoSmooth2 */
/* Not line for line: optimised (docs/OPTIMIZATIONS.md) when not dithering.
 * The dithering passes are the original's. */
/* smooths data in tem2[x][y] into tem[x][y]  */
void
DoSmooth2(void)
{
  if (DonDither & 4) {
    register int x, y = 0, z = 0, dir = 1;

    for (x = 0; x < HWLDX; x++) {
      for (; y != HWLDY && y != -1; y += dir) {
/*
	z += tem2[(x == 0) ? x : (x - 1)][y] +
	     tem2[(x == (HWLDX - 1)) ? x : (x + 1)][y] +
	     tem2[x][(y == 0) ? (0) : (y - 1)] +
	     tem2[x][(y == (HWLDY - 1)) ? y : (y + 1)] +
	     tem2[x][y];
	tem[x][y] = (unsigned char)(z >>2);
	z &= 0x3;
*/
	z += tem2[(x == 0) ? x : (x - 1)][y] +
	    tem2[(x == (HWLDX - 1)) ? x : (x + 1)][y] +
	    tem2[x][(y == 0) ? (0) : (y - 1)] +
	    tem2[x][(y == (HWLDY - 1)) ? y : (y + 1)] +
	    tem2[x][y];
	tem[x][y] = (unsigned char)(((unsigned char)z) >>2);
	z &= 3;
      }
      dir = -dir;
      y += dir;
    }
  } else {
    SMOOTH_HALF(tem2[0], tem[0]);	/* optimised */
  }
}


/* comefrom: PopDenScan */
/* from s_scan.c: ClrTemArray */
/* Not line for line: optimised (docs/OPTIMIZATIONS.md). tem is one block. */
void
ClrTemArray(void)
{
  memset(tem[0], 0, HWLDX * HWLDY);
}


/* comefrom: FireAnalysis */
/* from s_scan.c: SmoothFSMap */
void
SmoothFSMap(void)
{
  register short x, y, edge;

  for (x = 0; x < SmX; x++)
    for (y = 0; y < SmY; y++) {
      edge = 0;
      if (x) edge += FireStMap[x - 1][y];
      if (x < (SmX - 1)) edge += FireStMap[x + 1][y];
      if (y) edge += FireStMap[x][y - 1];
      if (y < (SmY - 1)) edge += FireStMap[x][y + 1];
      edge = (edge >>2) + FireStMap[x][y];
      STem[x][y] = edge >>1;
    }
  for (x = 0; x < SmX; x++)
    for (y = 0; y < SmY; y++)
      FireStMap[x][y] = STem[x][y];
}


/* comefrom: CrimeScan */
/* from s_scan.c: SmoothPSMap */
void
SmoothPSMap(void)
{
  register int x, y, edge;

  for (x = 0; x < SmX; x++)
    for (y = 0; y < SmY; y++) {
      edge = 0;
      if (x) edge += PoliceMap[x - 1][y];
      if (x < (SmX - 1)) edge += PoliceMap[x + 1][y];
      if (y) edge += PoliceMap[x][y - 1];
      if (y < (SmY - 1)) edge += PoliceMap[x][y + 1];
      edge = (edge >>2) + PoliceMap[x][y];
      STem[x][y] = edge >>1;
    }
  for (x = 0; x < SmX; x++)
    for (y = 0; y < SmY; y++)
      PoliceMap[x][y] = STem[x][y];
}


/* comefrom: PopDenScan */
/* from s_scan.c: DistIntMarket */
void
DistIntMarket(void)
{
  register short x, y, z;

  for (x = 0; x < SmX; x++)
    for (y = 0; y < SmY; y++) {
      z = GetDisCC(x <<2,y <<2);
      z = z <<2;
      z = 64 - z;
      ComRate[x][y] = z;
  }
}
