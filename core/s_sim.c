/* s_sim.c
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
 * 3DO, begun in 2026. It is translated from src/sim/s_sim.c of the original. */

#include "sim.h"
#include "platform_api.h"


/* Simulation */


short ValveFlag;
short CrimeRamp, PolluteRamp ;
short RValve, CValve, IValve;
short ResCap, ComCap, IndCap;
short CashFlow;
float EMarket = 4.0;
short DisasterEvent;
short DisasterWait;
short ScoreType;
short ScoreWait;
short PwrdZCnt;
short unPwrdZCnt;
short NewPower; /* post */
short AvCityTax;
short Scycle = 0;
short Fcycle = 0;
short Spdcycle = 0;
short DoInitialEval = 0;
short MeltX, MeltY;


/* comefrom: SimLoadInit */
/* from s_sim.c: DoNilPower */
void
DoNilPower(void)
{
  register short x, y, z;

  for (x = 0; x < WORLD_X; x++)
    for (y = 0; y < WORLD_Y; y++) {
      z = Map[x][y];
      if (z & ZONEBIT) {
	SMapX = x;
	SMapY = y;
	CChr = z;
	SetZPower();
      }
    }
}


/* from s_sim.c: DecTrafficMem */
/* tends to empty TrfDensity   */
void
DecTrafficMem(void)
{
  register short x, y, z;

  for (x = 0; x < HWLDX; x++)
    for (y = 0; y < HWLDY; y++)
      if ((z = TrfDensity[x][y])) {
	if (z > 24) {
	  if (z > 200) TrfDensity[x][y] = z - 34;
	  else TrfDensity[x][y] = z - 24;
	}
	else TrfDensity[x][y] = 0;
      }
}


/* from s_sim.c: DecROGMem */
/* tends to empty RateOGMem   */
void
DecROGMem(void)
{
  register short x, y, z;

  for (x = 0; x < SmX; x++)
    for (y = 0; y < SmY; y++)	{
      z = RateOGMem[x][y];
      if (z == 0) continue;
      if (z > 0)  {
	--RateOGMem[x][y];
	if (z > 200) RateOGMem[x][y] = 200;    /* prevent overflow */
	continue;
      }
      if (z < 0)  {
	++RateOGMem[x][y];
	if (z < -200) RateOGMem[x][y] = -200;
      }
    }
}


/* comefrom: Simulate DoSimInit */
/* from s_sim.c: ClearCensus */
void
ClearCensus(void)
{
  register short x, y, z;

  z = 0;
  PwrdZCnt = z;
  unPwrdZCnt = z;
  FirePop = z;
  RoadTotal = z;
  RailTotal = z;
  ResPop = z;
  ComPop = z;
  IndPop = z;
  ResZPop = z;
  ComZPop = z;
  IndZPop = z;
  HospPop = z;
  ChurchPop = z;
  PolicePop = z;
  FireStPop = z;
  StadiumPop = z;
  CoalPop = z;
  NuclearPop = z;
  PortPop = z;
  APortPop = z;
  PowerStackNum = z;		/* Reset before Mapscan */
  for (x = 0; x < SmX; x++)
    for (y = 0; y < SmY; y++) {
      FireStMap[x][y] = z;
      PoliceMap[x][y] = z;
    }
}


/* comefrom: Simulate */
/* from s_sim.c: CollectTax */
/* The float steps are pinned as docs/FLOATS.md gives them. z is unused, as
 * in the original. */
void
CollectTax(void)
{
  static float RLevels[3] = { 0.7, 0.9, 1.2 };
  static float FLevels[3] = { 1.4, 1.2, 0.8 };
  short z;

  CashFlow = 0;
  if (!TaxFlag) { /* if the Tax Port is clear  */
    /* XXX: do something with z */
    z = AvCityTax / 48;  /* post */
    (void)z;
    AvCityTax = 0;
    PoliceFund = PolicePop * 100;
    FireFund   = FireStPop * 100;
    RoadFund   = (QUAD)(float)((float)(RoadTotal + (RailTotal * 2)) *
			       RLevels[GameLevel]);
    TaxFund = (QUAD)(float)((float)((((QUAD)TotalPop * LVAverage) / 120) *
				    CityTax) * FLevels[GameLevel]);
    if (TotalPop) {	/* if there are people to tax  */
      CashFlow = (short)(TaxFund - (PoliceFund + FireFund + RoadFund));

      DoBudget();
    } else {
      RoadEffect = 32;
      PoliceEffect = 1000;
      FireEffect = 1000;
    }
  }
}


/* from s_sim.c: UpdateFundEffects */
/* The float steps are pinned as docs/FLOATS.md gives them. */
void
UpdateFundEffects(void)
{
  if (RoadFund)
    RoadEffect = (short)(int)((double)(float)((float)RoadSpend /
					     (float)RoadFund) * 32.0);
  else
    RoadEffect = 32;

  if (PoliceFund)
    PoliceEffect = (short)(int)((double)(float)((float)PoliceSpend /
					       (float)PoliceFund) * 1000.0);
  else
    PoliceEffect = 1000;

  if (FireFund)
    FireEffect = (short)(int)((double)(float)((float)FireSpend /
					     (float)FireFund) * 1000.0);
  else
    FireEffect = 1000;

  drawCurrPercents();
}


/* comefrom: Simulate DoSimInit */
/* from s_sim.c: MapScan */
/* Not line for line: optimised (docs/OPTIMIZATIONS.md). The original sets
 * CChr, CChr9, SMapX and SMapY for every tile and calls SetZPower and DoRoad
 * for every wire and road. Nearly all of those calls change nothing. Here the
 * four are kept in c, n and at, and stored before any function that may read
 * them is called (CALL) and at the end, so that they always hold what they
 * would in the original. A road is passed to DoRoad only if DoRoad would do
 * more than count it, and a power bit is written only if it changes.
 *
 * It relies on this: no function called from here changes NewPower or
 * RoadEffect, or reads RoadTotal. */
#define CALL(function) \
	{ \
	  CChr = c; \
	  CChr9 = n; \
	  SMapX = x; \
	  SMapY = YOF(p); \
	  function; \
	  c = CChr;	/* it may have changed them */ \
	  n = CChr9; \
	  at = 0; \
	}
#define YOF(p)	((unsigned int)((char *)(p) - (char *)column) >>1)

void
MapScan(int x1, int x2)
{
  register short *p, *end;
  register int c, n;
  register short *column;
  register unsigned int y;
  short *at;		/* the last tile SMapX and SMapY were set for */
  int x, atx, z, roads, power, worn, bit;
  short *pow;
  Byte *trf;

  c = CChr;
  n = CChr9;
  at = 0;
  atx = 0;
  roads = 0;
  power = NewPower;
  worn = RoadEffect < 30;

  for (x = x1; x < x2; x++)  {
    pow = &PowerMap[POWERWORD(x, 0)];
    bit = 1 << (x & 15);
    trf = TrfDensity[x >>1];
    column = Map[x];
    end = column + WORLD_Y;
    for (p = column; p < end; p++) {
      if ((c = *p)) {
	n = c & LOMASK;	/* Mask off status bits  */
	if (n >= FLOOD) {
	  if (n < ROADBASE) {
	    if (n >= FIREBASE) {
	      FirePop++;
	      if (!(Rand16() & 3)) CALL(DoFire())	/* 1 in 4 times */
	      else { at = p; atx = x; }
	      continue;
	    }
	    if (n < RADTILE)  CALL(DoFlood())
	    else CALL(DoRadTile())
	    continue;
	  }
	  at = p;
	  atx = x;

	  y = YOF(p);
	  if ((c & CONDBIT) && power) {		/* SetZPower */
	    if ((pow[POWERWORD(0, y)] & bit) ||
		(n == NUCLEAR) || (n == POWERPLANT)) {
	      if (!(c & PWRBIT)) *p = c | PWRBIT;
	    } else {
	      if (c & PWRBIT) *p = c & (~PWRBIT);
	    }
	  }

	  if (n < POWERBASE) {
	    if ((c & BURNBIT) && !worn) {
	      z = trf[y >>1] >>6;
	      if (z > 1) z--;
	      if (z == ((n < LTRFBASE) ? 0 : (n < HTRFBASE) ? 1 : 2)) {
		roads += (z == 2) ? 2 : 1;	/* DoRoad only counts it */
		continue;
	      }
	    }
	    CALL(DoRoad())
	    continue;
	  }

	  if (c & ZONEBIT) {	/* process Zones */
	    CALL(DoZone())
	    continue;
	  }

	  if ((n >= RAILBASE) &&
	      (n < RESBASE)) {
	    CALL(DoRail())
	    continue;
	  }
	  if ((n >= SOMETINYEXP) &&
	      (n <= LASTTINYEXP))  /* clear AniRubble */
	    *p = RUBBLE + (Rand16() & 3) + BULLBIT;
	}
      }
    }
  }

  CChr = c;
  CChr9 = n;
  if (at) {
    SMapX = atx;
    SMapY = at - Map[atx];
  }
  RoadTotal += roads;
}

#undef CALL
#undef YOF


/* comefrom: MapScan */
/* from s_sim.c: DoRail */
void
DoRail(void)
{
  RailTotal++;
  GenerateTrain(SMapX, SMapY);
  if (RoadEffect < 30) /* Deteriorating  Rail  */
    if (!(Rand16() & 511))
      if (!(CChr & CONDBIT))
	if (RoadEffect < (Rand16() & 31)) {
	  if (CChr9 < (RAILBASE + 2))
	    Map[SMapX][SMapY] = RIVER;
	  else
	    Map[SMapX][SMapY] = RUBBLE + (Rand16() & 3) + BULLBIT;
	  return;
	}
}


/* comefrom: MapScan */
/* from s_sim.c: DoRadTile */
void
DoRadTile(void)
{
  if (!(Rand16() & 4095)) Map[SMapX][SMapY] = 0; /* Radioactive decay */
}


/* comefrom: MapScan */
/* from s_sim.c: DoRoad */
void
DoRoad(void)
{
  register short Density, tden, z;
  static short DenTab[3] = { ROADBASE, LTRFBASE, HTRFBASE };

  RoadTotal++;
/*  GenerateBus(SMapX, SMapY); */
  if (RoadEffect < 30) /* Deteriorating Roads */
    if (!(Rand16() & 511))
      if (!(CChr & CONDBIT))
	if (RoadEffect < (Rand16() & 31)) {
	  if (((CChr9 & 15) < 2) || ((CChr9 & 15) == 15))
	    Map[SMapX][SMapY] = RIVER;
	  else
	    Map[SMapX][SMapY] = RUBBLE + (Rand16() & 3) + BULLBIT;
	  return;
	}

  if (!(CChr & BURNBIT)) { /* If Bridge */
    RoadTotal += 4;			
    if (DoBridge())  return;
  }
  if (CChr9 < LTRFBASE) tden = 0;
  else if (CChr9 < HTRFBASE) tden = 1;
  else {
    RoadTotal++;
    tden = 2;
  }

  Density = (TrfDensity[SMapX >>1][SMapY >>1]) >>6;  /* Set Traf Density  */
  if (Density > 1) Density--;
  if (tden != Density) { /* tden 0..2   */
    z = ((CChr9 - ROADBASE) & 15) + DenTab[Density];
    z += CChr & (ALLBITS - ANIMBIT);
    if (Density) z += ANIMBIT;
    Map[SMapX][SMapY] = z;
  }
}


/* comefrom: MapScan */
/* from s_sim.c: DoBridge */
int
DoBridge(void)
{
  static short HDx[7] = { -2,  2, -2, -1,  0,  1,  2 };
  static short HDy[7] = { -1, -1,  0,  0,  0,  0,  0 };
  static short HBRTAB[7] = {
    HBRDG1 | BULLBIT, HBRDG3 | BULLBIT, HBRDG0 | BULLBIT,
    RIVER, BRWH | BULLBIT, RIVER, HBRDG2 | BULLBIT };
  static short HBRTAB2[7] = {
    RIVER, RIVER, HBRIDGE | BULLBIT, HBRIDGE | BULLBIT, HBRIDGE | BULLBIT,
    HBRIDGE | BULLBIT, HBRIDGE | BULLBIT };
  static short VDx[7] = {  0,  1,  0,  0,  0,  0,  1 };
  static short VDy[7] = { -2, -2, -1,  0,  1,  2,  2 };
  static short VBRTAB[7] = {
    VBRDG0 | BULLBIT, VBRDG1 | BULLBIT, RIVER, BRWV | BULLBIT,
    RIVER, VBRDG2 | BULLBIT, VBRDG3 | BULLBIT };
  static short VBRTAB2[7] = {
    VBRIDGE | BULLBIT, RIVER, VBRIDGE | BULLBIT, VBRIDGE | BULLBIT,
    VBRIDGE | BULLBIT, VBRIDGE | BULLBIT, RIVER };
  register int z, x, y, MPtem;

  if (CChr9 == BRWV) { /*  Vertical bridge close */
    if ((!(Rand16() & 3)) &&
	(GetBoatDis() > 340))
      for (z = 0; z < 7; z++) { /* Close  */
	x = SMapX + VDx[z];
	y = SMapY + VDy[z];
	if (TestBounds(x, y))
	  if ((Map[x][y] & LOMASK) == (VBRTAB[z] & LOMASK))
	    Map[x][y] = VBRTAB2[z];
      }
    return (TRUE);
  }
  if (CChr9 == BRWH) { /*  Horizontal bridge close  */
    if ((!(Rand16() & 3)) &&
	(GetBoatDis() > 340))
      for (z = 0; z < 7; z++) { /* Close  */
	x = SMapX + HDx[z];
	y = SMapY + HDy[z];
	if (TestBounds(x, y))
	  if ((Map[x][y] & LOMASK) == (HBRTAB[z] & LOMASK))
	    Map[x][y] = HBRTAB2[z];
      }
    return (TRUE);
  }

  if ((GetBoatDis() < 300) || (!(Rand16() & 7))) {
    if (CChr9 & 1) {
      if (SMapX < (WORLD_X - 1))
	if (Map[SMapX + 1][SMapY] == CHANNEL) { /* Vertical open */
	  for (z = 0; z < 7; z++) {
	    x = SMapX + VDx[z];
	    y = SMapY + VDy[z];
	    if (TestBounds(x, y))  {
	      MPtem = Map[x][y];
	      if ((MPtem == CHANNEL) ||
		  ((MPtem & 15) == (VBRTAB2[z] & 15)))
		Map[x][y] = VBRTAB[z];
	    }
	  }
	  return (TRUE);
	}
      return (FALSE);
    } else {
      if (SMapY > 0)
	if (Map[SMapX][SMapY - 1] == CHANNEL) { /* Horizontal open  */
	  for (z = 0; z < 7; z++) {
	    x = SMapX + HDx[z];
	    y = SMapY + HDy[z];
	    if (TestBounds(x, y)) {
	      MPtem = Map[x][y];
	      if (((MPtem & 15) == (HBRTAB2[z] & 15)) ||
		  (MPtem == CHANNEL))
		Map[x][y] = HBRTAB[z];
	    }
	  }
	  return (TRUE);
	}
      return (FALSE);
    }
  }
  return (FALSE);
}


/* from s_sim.c: GetBoatDis */
int
GetBoatDis(void)
{
  register int dist, mx, my, dx, dy;
  SimSprite *sprite;

  dist = 99999;
  mx = (SMapX <<4) + 8;
  my = (SMapY <<4) + 8;

  for (sprite = sim->sprite; sprite != NULL; sprite = sprite->next) {
    if ((sprite->type == SHI) &&
	(sprite->frame != 0)) {
      if ((dx = sprite->x + sprite->x_hot - mx) < 0) dx = -dx;
      if ((dy = sprite->y + sprite->y_hot - my) < 0) dy = -dy;
      dx += dy;
      if (dx < dist) dist = dx;
    }
  }
  return (dist);
}


/* comefrom: MapScan */
/* from s_sim.c: DoFire */
void
DoFire(void)
{
  static short DX[4] = { -1,  0,  1,  0 };
  static short DY[4] = {  0, -1,  0,  1 };
  register short z, Xtem, Ytem, Rate, c;

  for (z = 0; z < 4; z++) {
    if (!(Rand16() & 7)) {
      Xtem = SMapX + DX[z];
      Ytem = SMapY + DY[z];
      if (TestBounds(Xtem, Ytem)) {
	c = Map[Xtem][Ytem];
	if (c & BURNBIT) {
	  if (c & ZONEBIT) {
	    FireZone(Xtem, Ytem, c);
	    if ((c & LOMASK) > IZB)  { /*  Explode  */
	      MakeExplosionAt((Xtem <<4) + 8, (Ytem <<4) + 8);
	    }
	  }
	  Map[Xtem][Ytem] = FIRE + (Rand16() & 3) + ANIMBIT;
	}
      }
    }
  }
  z = FireRate[SMapX >>3][SMapY >>3];
  Rate = 10;
  if (z) {
    Rate = 3;
    if (z > 20) Rate = 2;
    if (z > 100) Rate = 1;
  }
  if (!Rand(Rate))
    Map[SMapX][SMapY] = RUBBLE + (Rand16() & 3) + BULLBIT;
}


/* comefrom: DoFire MakeFlood */
/* from s_sim.c: FireZone */
void
FireZone(int Xloc, int Yloc, int ch)
{
  register short Xtem, Ytem;
  short x, y, XYmax;

  RateOGMem[Xloc >>3][Yloc >>3] -= 20;

  ch = ch & LOMASK;
  if (ch < PORTBASE)
    XYmax = 2;
  else
    if (ch == AIRPORT)
      XYmax = 5;
    else
      XYmax = 4;

  for (x = -1; x < XYmax; x++)
    for (y = -1; y < XYmax; y++) {
      Xtem = Xloc + x;
      Ytem = Yloc + y;
      if ((Xtem < 0) || (Xtem > (WORLD_X - 1)) ||
	  (Ytem < 0) || (Ytem > (WORLD_Y - 1)))
	continue;
      if ((short)(Map[Xtem][Ytem] & LOMASK) >= ROADBASE) /* post release */
	Map[Xtem][Ytem] |= BULLBIT;
    }
}


/* comefrom: DoSPZone DoHospChur */
/* from s_sim.c: RepairZone */
void
RepairZone(short ZCent, short zsize)
{
  short cnt;
  register short x, y, ThCh;

  zsize--;
  cnt = 0;
  for (y = -1; y < zsize; y++)
    for (x = -1; x < zsize; x++) {
      int xx = SMapX + x;
      int yy = SMapY + y;
      cnt++;
      if (TestBounds(xx, yy)) {
	ThCh = Map[xx][yy];
	if (ThCh & ZONEBIT) continue;
	if (ThCh & ANIMBIT) continue;
	ThCh = ThCh & LOMASK;
	if ((ThCh < RUBBLE) || (ThCh >= ROADBASE)) {
	  Map[xx][yy] = ZCent - 3 - zsize + cnt + CONDBIT + BURNBIT;
	}
      }
    }
}


/* comefrom: DoZone */
/* from s_sim.c: DoSPZone */
void
DoSPZone(short PwrOn)
{
  static short MltdwnTab[3] = { 30000, 20000, 10000 };  /* simadj */
  register int z;

  switch (CChr9) {

  case POWERPLANT:
    CoalPop++;
    if (!(CityTime & 7))
      RepairZone(POWERPLANT, 4); /* post */
    PushPowerStack();
    CoalSmoke(SMapX, SMapY);
    return;

  case NUCLEAR:
    if (!NoDisasters && !Rand(MltdwnTab[GameLevel])) {
      DoMeltdown(SMapX, SMapY);
      return;
    }
    NuclearPop++;
    if (!(CityTime & 7))
      RepairZone(NUCLEAR, 4); /* post */
    PushPowerStack();
    return;

  case FIRESTATION:
    FireStPop++;
    if (!(CityTime & 7))
      RepairZone(FIRESTATION, 3); /* post */

    if (PwrOn)
      z = FireEffect;			/* if powered get effect  */
    else
      z = FireEffect >>1;		/* from the funding ratio  */

    if (!FindPRoad())
      z = z >>1;			/* post FD's need roads  */

    FireStMap[SMapX >>3][SMapY >>3] += z;
    return;

  case POLICESTATION:
    PolicePop++;
    if (!(CityTime & 7))
      RepairZone(POLICESTATION, 3); /* post */

    if (PwrOn)
      z = PoliceEffect;
    else
      z = PoliceEffect >>1;

    if (!FindPRoad())
      z = z >>1; /* post PD's need roads */

    PoliceMap[SMapX >>3][SMapY >>3] += z;
    return;

  case STADIUM:
    StadiumPop++;
    if (!(CityTime & 15))
      RepairZone(STADIUM, 4);
    if (PwrOn)
      if (!((CityTime + SMapX + SMapY) & 31)) {	/* post release */
	DrawStadium(FULLSTADIUM);
	Map[SMapX + 1][SMapY] = FOOTBALLGAME1 + ANIMBIT;
	Map[SMapX + 1][SMapY + 1] = FOOTBALLGAME2 + ANIMBIT;
      }
    return;

 case FULLSTADIUM:
    StadiumPop++;
    if (!((CityTime + SMapX + SMapY) & 7))	/* post release */
      DrawStadium(STADIUM);
    return;

 case AIRPORT:
    APortPop++;
    if (!(CityTime & 7))
      RepairZone(AIRPORT, 6);

    if (PwrOn) { /* post */
      if ((Map[SMapX + 1][SMapY - 1] & LOMASK) == RADAR)
	Map[SMapX + 1][SMapY - 1] = RADAR + ANIMBIT + CONDBIT + BURNBIT;
    } else
      Map[SMapX + 1][SMapY - 1] = RADAR + CONDBIT + BURNBIT;

    if (PwrOn)
      DoAirport();
    return;

 case PORT:
    PortPop++;
    if ((CityTime & 15) == 0) {
      RepairZone(PORT, 4);
    }
    if (PwrOn &&
	(GetSprite(SHI) == NULL)) {
      GenerateShip();
    }
    return;
  }
}


/* comefrom: DoSPZone */
/* from s_sim.c: DrawStadium */
void
DrawStadium(int z)
{
  register int x, y;

  z = z - 5;
  for (y = (SMapY - 1); y < (SMapY + 3); y++)
    for (x = (SMapX - 1); x < (SMapX + 3); x++)
      Map[x][y] = (z++) | BNCNBIT;
  Map[SMapX][SMapY] |= ZONEBIT | PWRBIT;
}


/* comefrom: DoSPZone */
/* from s_sim.c: DoAirport */
void
DoAirport(void)
{
  if (!(Rand(5))) {
    GeneratePlane(SMapX, SMapY);
    return;
  }
  if (!(Rand(12)))
    GenerateCopter(SMapX, SMapY);
}


/* comefrom: DoSPZone */
/* from s_sim.c: CoalSmoke */
void
CoalSmoke(int mx, int my)
{
  static short SmTb[4] = { COALSMOKE1, COALSMOKE2, COALSMOKE3, COALSMOKE4 };
  static short dx[4] = {  1,  2,  1,  2 };
  static short dy[4] = { -1, -1,  0,  0 };
  register short x;

  for (x = 0; x < 4; x++)
    Map[mx + dx[x]][my + dy[x]] =
      SmTb[x] | ANIMBIT | CONDBIT | PWRBIT | BURNBIT;
}


/* comefrom: DoSPZone MakeMeltdown */
/* from s_sim.c: DoMeltdown */
void
DoMeltdown(int SX, int SY)
{
  register int x, y, z, t;

  MeltX = SX; MeltY = SY;

  MakeExplosion(SX - 1, SY - 1);
  MakeExplosion(SX - 1, SY + 2);
  MakeExplosion(SX + 2, SY - 1);
  MakeExplosion(SX + 2, SY + 2);

  for (x = (SX - 1); x < (SX + 3); x++)
    for (y = (SY - 1); y < (SY + 3); y++)
      Map[x][y] = FIRE + (Rand16() & 3) + ANIMBIT;

  for (z = 0; z < 200; z++)  {
    x = SX - 20 + Rand(40);
    y = SY - 15 + Rand(30);
    if ((x < 0) || (x >= WORLD_X) ||
	(y < 0) || (y >= WORLD_Y))
      continue;
    t = Map[x][y];
    if (t & ZONEBIT)
      continue;
    if ((t & BURNBIT) || (t == 0))
      Map[x][y] = RADTILE;
  }

  ClearMes();
  SendMesAt(-43, SX, SY);
}


#define RANDOM_RANGE 0xffff

/* from s_sim.c: Rand */
short
Rand(short range)
{
  int maxMultiple, rnum;

  range++;
  maxMultiple = RANDOM_RANGE / range;
  maxMultiple *= range;
  while ((rnum = Rand16()) >= maxMultiple)
    continue;
  return (rnum % range);
}


/* from s_sim.c: Rand16 */
int
Rand16(void)
{
  return (sim_rand());
}


/* from s_sim.c: Rand16Signed */
int
Rand16Signed(void)
{
  int i = sim_rand();

  if (i > 32767) {
    i = 32767 - i;
  }
  return (i);
}


/* from s_sim.c: RandomlySeedRand */
void
RandomlySeedRand(void)
{
  int seed, r;

  /* The original reads the clock, then steps the generator. */
  seed = SeedValue();
  r = sim_rand();
  SeedRand(seed ^ r);
}


/* from s_sim.c: SeedRand */
void
SeedRand(int seed)
{
  sim_srand(seed);
}
