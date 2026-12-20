/* w_tool.c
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
 * 3DO, begun in 2026. It is translated from src/sim/w_tool.c of the original. */

#include "sim.h"
#include "platform_api.h"


int OverRide = 0;
int PendingTool = -1;
int PendingX;
int PendingY;


/* from w_tool.c: checkBigZone */
short
checkBigZone(short id, short *deltaHPtr, short *deltaVPtr)
{
  switch (id) {
  case POWERPLANT:	/* check coal plant */
  case PORT:		/* check sea port */
  case NUCLEAR:		/* check nuc plant */
  case STADIUM:		/* check stadium */
    *deltaHPtr = 0;	*deltaVPtr = 0;		return (4);

  case POWERPLANT + 1:	/* check coal plant */
  case COALSMOKE3:	/* check coal plant, smoke */
  case COALSMOKE3 + 1:	/* check coal plant, smoke */
  case COALSMOKE3 + 2:	/* check coal plant, smoke */
  case PORT + 1:	/* check sea port */
  case NUCLEAR + 1:	/* check nuc plant */
  case STADIUM + 1:	/* check stadium */
    *deltaHPtr = -1;	*deltaVPtr = 0;		return (4);

  case POWERPLANT + 4:	/* check coal plant */
  case PORT + 4:	/* check sea port */
  case NUCLEAR + 4:	/* check nuc plant */
  case STADIUM + 4:	/* check stadium */
    *deltaHPtr = 0;	*deltaVPtr = -1;	return (4);

  case POWERPLANT + 5:	/* check coal plant */
  case PORT + 5:	/* check sea port */
  case NUCLEAR + 5:	/* check nuc plant */
  case STADIUM + 5:	/* check stadium */
    *deltaHPtr = -1;	*deltaVPtr = -1;	return (4);

    /* check airport */
    /*** first row ***/
  case AIRPORT:
    *deltaHPtr = 0;	*deltaVPtr = 0;		return (6);
  case AIRPORT + 1:
    *deltaHPtr = -1;	*deltaVPtr = 0;		return (6);
  case AIRPORT + 2:
    *deltaHPtr = -2;	*deltaVPtr = 0;		return (6);
  case AIRPORT + 3:
    *deltaHPtr = -3;	*deltaVPtr = 0;		return (6);

    /*** second row ***/
  case AIRPORT + 6:
    *deltaHPtr = 0;	*deltaVPtr = -1;	return (6);
  case AIRPORT + 7:
    *deltaHPtr = -1;	*deltaVPtr = -1;	return (6);
  case AIRPORT + 8:
    *deltaHPtr = -2;	*deltaVPtr = -1;	return (6);
  case AIRPORT + 9:
    *deltaHPtr = -3;	*deltaVPtr = -1;	return (6);

    /*** third row ***/
  case AIRPORT + 12:
    *deltaHPtr = 0;	*deltaVPtr = -2;	return (6);
  case AIRPORT + 13:
    *deltaHPtr = -1;	*deltaVPtr = -2;	return (6);
  case AIRPORT + 14:
    *deltaHPtr = -2;	*deltaVPtr = -2;	return (6);
  case AIRPORT + 15:
    *deltaHPtr = -3;	*deltaVPtr = -2;	return (6);

    /*** fourth row ***/
  case AIRPORT + 18:
    *deltaHPtr = 0;	*deltaVPtr = -3;	return (6);
  case AIRPORT + 19:
    *deltaHPtr = -1;	*deltaVPtr = -3;	return (6);
  case AIRPORT + 20:
    *deltaHPtr = -2;	*deltaVPtr = -3;	return (6);
  case AIRPORT + 21:
    *deltaHPtr = -3;	*deltaVPtr = -3;	return (6);

  default:
    *deltaHPtr = 0;	*deltaVPtr = 0;		return (0);
  }
}



/* from w_tool.c: tally */
int
tally(short tileValue)
{
  /* can we autobulldoze this tile? */
  if (((tileValue >= FIRSTRIVEDGE) &&
       (tileValue <= LASTRUBBLE)) || 
      ((tileValue >= (POWERBASE + 2)) &&
       (tileValue <= (POWERBASE + 12))) ||
      ((tileValue >= TINYEXP) &&
       (tileValue <= (LASTTINYEXP + 2)))) { /* ??? */
    return (1);
  } else {
    return (0);
  }
}


/* from w_tool.c: checkSize */
short
checkSize(short temp)
{
  /* check for the normal com, resl, ind 3x3 zones & the fireDept & PoliceDept */
  if (((temp >= (RESBASE - 1)) && (temp  <= (PORTBASE - 1))) ||
      ((temp >= (LASTPOWERPLANT + 1)) && (temp <= (POLICESTATION + 4)))) {
    return (3);
  } else if (((temp >= PORTBASE) && (temp <= LASTPORT)) ||
	     ((temp >= COALBASE) && (temp <= LASTPOWERPLANT)) ||
	     ((temp >= STADIUMBASE) && (temp <= LASTZONE))) {
    return (4);
  }
  return (0);
}


/* comefrom: processWand */
/* from w_tool.c: put3x3Rubble */
void
put3x3Rubble(short x, short y)
{
  register int xx, yy, zz;
	
  for (xx = x - 1; xx < x + 2; xx++) {
    for (yy = y - 1; yy < y + 2; yy++)  {
      if (TestBounds(xx, yy)) {
	zz = Map[xx][yy] & LOMASK;
	if ((zz != RADTILE) && (zz != 0)) {
	  Map[xx][yy] =
	    (DoAnimation
	     ? (TINYEXP + Rand(2))
	     : SOMETINYEXP)
	    | ANIMBIT | BULLBIT;
	}
      }
    }
  }
}


/* comefrom: processWand */
/* from w_tool.c: put4x4Rubble */
void
put4x4Rubble(short x, short y)
{
  register int xx, yy, zz;
	
  for (xx = x - 1; xx < x + 3; xx++) {
    for (yy = y - 1; yy < y + 3; yy++) {
      if (TestBounds(xx, yy)) {
	zz = Map[xx][yy] & LOMASK;
	if ((zz != RADTILE) && (zz != 0)) {
	  Map[xx][yy] =
	    (DoAnimation
	     ? (TINYEXP + Rand(2))
	     : SOMETINYEXP)
	    | ANIMBIT | BULLBIT;
	}
      }
    }
  }
}


/* comefrom: processWand */
/* from w_tool.c: put6x6Rubble */
void
put6x6Rubble(short x, short y)
{
  register int xx, yy, zz;

  for (xx = x - 1; xx < x + 5; xx++) {
    for (yy = y - 1; yy < y + 5; yy++)  {
      if (TestBounds(xx, yy)) {
	zz = Map[xx][yy] & LOMASK;
	if ((zz != RADTILE) && (zz != 0)) {
	  Map[xx][yy] =
	    (DoAnimation
	     ? (TINYEXP + Rand(2))
	     : SOMETINYEXP)
	    | ANIMBIT | BULLBIT;
	}
      }
    }
  }
}


/* from w_tool.c: DidTool */
/* Split: the original's Eval of "UIDidTool<name> <view> x y" is UIDidTool,
 * which is given the view to name. */
void
DidTool(SimView *view, char *name, short x, short y)
{
  if (view != NULL) {
    UIDidTool(name, view, x, y);
  }
}


/* from w_tool.c: bulldozer_tool */
int
bulldozer_tool(SimView *view, short x, short y)
{
  unsigned short currTile, temp;
  short zoneSize, deltaH, deltaV;
  int result = 1;

  if ((x < 0) || (x > (WORLD_X - 1)) ||
      (y < 0) || (y > (WORLD_Y - 1))) {
    return -1;
  }

  currTile = Map[x][y];
  temp = currTile & LOMASK;

  if (currTile & ZONEBIT) { /* zone center bit is set */
    if (TotalFunds > 0) {
      Spend(1);
      switch (checkSize(temp)) {
      case 3:
	MakeSound("city", "Explosion-High");
	put3x3Rubble(x, y);
	break;

      case 4:
	put4x4Rubble(x, y);
	MakeSound("city", "Explosion-Low");
	break;

      case 6: 
	MakeSound("city", "Explosion-High");
	MakeSound("city", "Explosion-Low");
	put6x6Rubble(x, y);
	break;

      default:
	break;
      }
    }
  } else if ((zoneSize = checkBigZone(temp, &deltaH, &deltaV))) {
    if (TotalFunds > 0) {
      Spend(1);
      switch (zoneSize) {
      case 3:
	MakeSound("city", "Explosion-High");
	break;

      case 4:
	MakeSound("city", "Explosion-Low");
	put4x4Rubble(x + deltaH, y + deltaV);
	break;

      case 6: 
	MakeSound("city", "Explosion-High");
	MakeSound("city", "Explosion-Low");
	put6x6Rubble(x + deltaH, y + deltaV);
	break;
      }
    }
  } else {
    if (temp == RIVER || temp == REDGE || temp == CHANNEL) {
      if (TotalFunds >= 6) {
	result = ConnecTile(x, y, &Map[x][y], 1);
	if (temp != (Map[x][y] & LOMASK)) {
	  Spend(5);
	}
      } else {
	result = 0;
      }
    } else {
      result = ConnecTile(x, y, &Map[x][y], 1);
    }
  }
  UpdateFunds();
  if (result == 1) {
    DidTool(view, "Dozr", x, y);
  }
  return result;
}
