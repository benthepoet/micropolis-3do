/* w_sim.c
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
 * 3DO, begun in 2026. It is translated from src/sim/w_sim.c of the original. */

/* The original's "sim" Tcl commands that set something, split
 * (docs/FUNCTION_MAP.md, w_sim.h): each keeps its setting branch and its
 * checks, takes the value as an int, and returns TCL_OK or TCL_ERROR as
 * the command did. Reading a value is reading the global, which the
 * command's result text only printed. SimCmdCityFileName takes a text. Any
 * other value the platform gives is a number, so the command's Tcl_GetInt never fails here. */

#include "string.h"
#include "sim.h"
#include "platform_api.h"


#define ACCESS_INT(var) \
  int SimCmd##var(int val) \
  { \
    var = val; \
    return (TCL_OK); \
  }

/* from w_sim.c: SimCmdLakeLevel */
ACCESS_INT(LakeLevel)
/* from w_sim.c: SimCmdTreeLevel */
ACCESS_INT(TreeLevel)
/* from w_sim.c: SimCmdCurveLevel */
ACCESS_INT(CurveLevel)
/* from w_sim.c: SimCmdCreateIsland */
ACCESS_INT(CreateIsland)
/* from w_sim.c: SimCmdOverRide */
ACCESS_INT(OverRide)
/* from w_sim.c: SimCmdPendingTool */
ACCESS_INT(PendingTool)
/* from w_sim.c: SimCmdPendingX */
ACCESS_INT(PendingX)
/* from w_sim.c: SimCmdPendingY */
ACCESS_INT(PendingY)


/* from w_sim.c: SimCmdSkip */
int SimCmdSkip(int skip)
{
  if (skip < 0) {
    return (TCL_ERROR);
  }
  sim_skip = skip;

  return (TCL_OK);
}


/* from w_sim.c: SimCmdDelay */
int SimCmdDelay(int delay)
{
  if (delay < 0) {
    return (TCL_ERROR);
  }
  sim_delay = delay; Kick();

  return (TCL_OK);
}


/* from w_sim.c: SimCmdFunds */
/* The platform calls it SetFundsTo, as the core already has the
 * original's SetFunds. Like the command, it sets TotalFunds without
 * SetFunds. */
int SimCmdFunds(int funds)
{
  if (funds < 0) {
    return (TCL_ERROR);
  }
  TotalFunds = funds;
  MustUpdateFunds = 1;
  Kick();

  return (TCL_OK);
}


/* from w_sim.c: SimCmdTaxRate */
int SimCmdTaxRate(int tax)
{
  if ((tax < 0) || (tax > 20)) {
    return (TCL_ERROR);
  }
  CityTax = (short)tax;
  drawBudgetWindow(); Kick();

  return (TCL_OK);
}


/* from w_sim.c: SimCmdFireFund */
int SimCmdFireFund(int percent)
{
  if ((percent < 0) || (percent > 100)) {
    return (TCL_ERROR);
  }
  firePercent = (float)(percent / 100.0);
  FireSpend = (fireMaxValue * percent) / 100;
  UpdateFundEffects(); Kick();

  return (TCL_OK);
}


/* from w_sim.c: SimCmdPoliceFund */
int SimCmdPoliceFund(int percent)
{
  if ((percent < 0) || (percent > 100)) {
    return (TCL_ERROR);
  }
  policePercent = (float)(percent / 100.0);
  PoliceSpend = (policeMaxValue * percent) / 100;
  UpdateFundEffects(); Kick();

  return (TCL_OK);
}


/* from w_sim.c: SimCmdRoadFund */
int SimCmdRoadFund(int percent)
{
  if ((percent < 0) || (percent > 100)) {
    return (TCL_ERROR);
  }
  roadPercent = (float)(percent / 100.0);
  RoadSpend = (roadMaxValue * percent) / 100;
  UpdateFundEffects(); Kick();

  return (TCL_OK);
}


/* from w_sim.c: SimCmdAutoBudget */
int SimCmdAutoBudget(int val)
{
  if ((val < 0) || (val > 1)) {
    return (TCL_ERROR);
  }
  autoBudget = (short)val;
  MustUpdateOptions = 1; Kick();
  UpdateBudget();

  return (TCL_OK);
}


/* from w_sim.c: SimCmdAutoGoto */
int SimCmdAutoGoto(int val)
{
  if ((val < 0) || (val > 1)) {
    return (TCL_ERROR);
  }
  autoGo = (short)val;
  MustUpdateOptions = 1; Kick();

  return (TCL_OK);
}


/* from w_sim.c: SimCmdAutoBulldoze */
int SimCmdAutoBulldoze(int val)
{
  if ((val < 0) || (val > 1)) {
    return (TCL_ERROR);
  }
  autoBulldoze = (short)val;
  MustUpdateOptions = 1; Kick();

  return (TCL_OK);
}


/* from w_sim.c: SimCmdDisasters */
int SimCmdDisasters(int val)
{
  if ((val < 0) || (val > 1)) {
    return (TCL_ERROR);
  }
  NoDisasters = (short)(val ? 0 : 1);
  MustUpdateOptions = 1; Kick();

  return (TCL_OK);
}


/* from w_sim.c: SimCmdSound */
int SimCmdSound(int val)
{
  if ((val < 0) || (val > 1)) {
    return (TCL_ERROR);
  }
  UserSoundOn = (short)val;
  MustUpdateOptions = 1; Kick();

  return (TCL_OK);
}


/* from w_sim.c: SimCmdFill */
/* The tile is an int that the map's shorts truncate, as
 * the original's assignment does. */
int SimCmdFill(int tile)
{
  int x, y;

  for (x = 0; x < WORLD_X; x++) {
    for (y = 0; y < WORLD_Y; y++) {
      Map[x][y] = (short)tile;
    }
  }
  return (TCL_OK);
}


/* from w_sim.c: SimCmdDynamicData */
/* Sets entry index. The command's check of index also guards reading it,
 * which here is reading DynamicData. */
int SimCmdDynamicData(int index, int val)
{
  if ((index < 0) ||
      (index >= 32)) {
    return (TCL_ERROR);
  }

  DynamicData[index] = val;
  NewMapFlags[DYMAP] = 1;
  Kick();

  return (TCL_OK);
}


/* from w_sim.c: SimCmdResetDynamic */
int SimCmdResetDynamic(void)
{
  int i;

  for (i = 0; i < 16; i++) {
    DynamicData[i] = (i & 1) ? 99999 : -99999;
  }
  NewMapFlags[DYMAP] = 1;
  Kick();
  return (TCL_OK);
}


/* from w_sim.c: SimCmdDoAnimation */
int SimCmdDoAnimation(int val)
{
  DoAnimation = val;
  MustUpdateOptions = 1; Kick();

  return (TCL_OK);
}


/* from w_sim.c: SimCmdDoMessages */
int SimCmdDoMessages(int val)
{
  DoMessages = val;
  MustUpdateOptions = 1; Kick();

  return (TCL_OK);
}


/* from w_sim.c: SimCmdDoNotices */
int SimCmdDoNotices(int val)
{
  DoNotices = val;
  MustUpdateOptions = 1; Kick();

  return (TCL_OK);
}


/* from w_sim.c: SimCmdCityFileName */
/* Split: ckfree and ckalloc are MemFree and MemAlloc. The original asks
 * ckalloc for strlen(argv[0]) + 1 bytes, 4 for "sim", and writes past
 * them. The port asks for the name's own length, the one change in what
 * this file does (BUG-018, the owner's decision). */
int SimCmdCityFileName(char *name)
{
  if (CityFileName != NULL) {
    MemFree(CityFileName);
    CityFileName = NULL;
  }
  if (name[0] != '\0') {
    CityFileName = (char *)MemAlloc(strlen(name) + 1);
    strcpy(CityFileName, name);
  }

  return (TCL_OK);
}


/* from w_sim.c: SimCmdNeedRest */
int SimCmdNeedRest(int needRest)
{
  NeedRest = needRest;

  return (TCL_OK);
}
