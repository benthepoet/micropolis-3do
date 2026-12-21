/* sim.h:  Main include file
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
 * 3DO, begun in 2026. It is translated from src/sim/headers/ of the original. */

#ifndef CORE_SIM_H
#define CORE_SIM_H

#include "stddef.h"	/* NULL */
/* The 3DO's stddef.h is empty; its NULL is in types_null.h, which is not a
 * standard header. */
#ifndef NULL
#define NULL ((void *)0)
#endif

/* As the pinned build. */
#define NO_AIRCRASH

#define QUAD long

typedef unsigned char Byte;
typedef Byte * Ptr;

/* The sizes the original's arithmetic relies on (docs/PORT_PLAN.md,
 * Portability hazards). A wrong one gives an array of -1 elements. */
typedef char check_short_is_16_bits[sizeof(short) == 2 ? 1 : -1];
typedef char check_int_is_32_bits[sizeof(int) == 4 ? 1 : -1];
typedef char check_long_is_32_bits[sizeof(long) == 4 ? 1 : -1];

/* Constants, as in the original */

#define TRUE		 1
#define FALSE		 0

#ifdef MEGA
#define SimWidth	(120 * MEGA)
#define SimHeight	(100 * MEGA)
#else
#define SimWidth	120
#define SimHeight	100
#endif

#define WORLD_X		SimWidth
#define WORLD_Y		SimHeight
#define HWLDX		(SimWidth >>1)
#define HWLDY		(SimHeight >>1)
#define QWX		(SimWidth >>2)
#define QWY		(SimHeight >>2)
#define SmX		(SimWidth >>3)
#define SmY		((SimHeight + 7) >>3)

#define EDITOR_W (WORLD_X * 16)
#define EDITOR_H (WORLD_Y * 16)
#define MAP_W (WORLD_X * 3)
#define MAP_H (WORLD_Y * 3)

#define NIL		0
#define HORIZ		1
#define VERT		0

#define PROBNUM 10

#define HISTLEN		480
#define MISCHISTLEN	240

#define POWERMAPROW		((WORLD_X + 15) / 16)

#ifdef MEGA
#define POWERMAPLEN		((QUAD)(2 * POWERMAPROW * WORLD_Y))
#define POWERWORD(x, y)		((((QUAD)(x)) >>4) + (((QUAD)(y)) * POWERMAPROW))
#else
#define POWERMAPLEN		1700 /* ??? PWRMAPSIZE */
#define POWERWORD(x, y)		(((x) >>4) + ((y) <<3))
#endif

#define SETPOWERBIT(x, y)	PowerMap[POWERWORD((x), (y))] |= 1 << ((x) & 15)
#define PWRMAPSIZE		(POWERMAPROW * WORLD_Y)
#define PWRSTKSIZE		((WORLD_X * WORLD_Y) / 4)

#define ALMAP 0 /* all */
#define REMAP 1 /* residential */
#define COMAP 2 /* commercial */
#define INMAP 3 /* industrial */

#define PRMAP 4 /* power */
#define RDMAP 5 /* road */

#define PDMAP 6 /* population density */
#define RGMAP 7 /* rate of growth */

#define TDMAP 8 /* traffic density */
#define PLMAP 9 /* pollution */
#define CRMAP 10 /* crime */
#define LVMAP 11 /* land value */

#define FIMAP 12 /* fire radius */
#define POMAP 13 /* police radius */
#define DYMAP 14 /* dynamic */

#define NMAPS 15

/* These adjust frequency in Simulate() */

#define VALVERATE 2
#define CENSUSRATE 4
#define TAXFREQ 48

/* These are names of the 16 colors */
#define COLOR_WHITE		0
#define COLOR_YELLOW		1
#define COLOR_ORANGE		2
#define COLOR_RED		3
#define COLOR_DARKRED		4
#define COLOR_DARKBLUE		5
#define COLOR_LIGHTBLUE		6
#define COLOR_BROWN		7
#define COLOR_LIGHTGREEN	8
#define COLOR_DARKGREEN		9
#define COLOR_OLIVE		10
#define COLOR_LIGHTBROWN	11
#define COLOR_LIGHTGRAY		12
#define COLOR_MEDIUMGRAY	13
#define COLOR_DARKGRAY		14
#define COLOR_BLACK		15

/* Status Bits */

#define PWRBIT		32768	/*20	bit 15	*/
#define CONDBIT		16384	/*10	bit 14	*/
#define BURNBIT		8192	/*8	bit 13	*/
#define BULLBIT		4096	/*4	bit 12	*/
#define ANIMBIT		2048	/*2	bit 11	*/
#define ZONEBIT		1024	/*1	bit 10	*/
#define ALLBITS		64512	/*  mask for upper 6 bits	*/
#define LOMASK		1023	/*	mask for low 10 bits	*/

#define BLBNBIT		(BULLBIT+BURNBIT)
#define BLBNCNBIT	(BULLBIT+BURNBIT+CONDBIT)
#define BNCNBIT		(BURNBIT+CONDBIT)

/* Object & Sound Numbers */

#define TRA		1
#define COP		2
#define AIR		3
#define SHI		4
#define GOD		5
#define TOR		6
#define EXP		7
#define BUS		8

/* Max # of Objects */

#define OBJN		9

/* Graph Histories */
#define RES_HIST	0
#define COM_HIST	1
#define IND_HIST	2
#define MONEY_HIST	3
#define CRIME_HIST	4
#define POLLUTION_HIST	5
#define HISTORIES	6
#define ALL_HISTORIES	((1 <<HISTORIES) - 1)

/* Character Mapping */

#define DIRT		0
#define RIVER		2
#define REDGE		3
#define CHANNEL		4
#define FIRSTRIVEDGE	5
#define LASTRIVEDGE	20
#define TREEBASE	21
#define LASTTREE	36
#define WOODS		37
#define UNUSED_TRASH1	38
#define UNUSED_TRASH2	39
#define WOODS2		40
#define WOODS3		41
#define WOODS4		42
#define WOODS5		43
#define RUBBLE		44
#define LASTRUBBLE	47
#define FLOOD		48
#define LASTFLOOD	51
#define RADTILE		52
#define UNUSED_TRASH3	53
#define UNUSED_TRASH4	54
#define UNUSED_TRASH5	55
#define FIRE		56
#define FIREBASE	56
#define LASTFIRE	63
#define ROADBASE	64
#define HBRIDGE		64
#define VBRIDGE		65
#define ROADS		66
#define INTERSECTION	76
#define HROADPOWER	77
#define VROADPOWER	78
#define BRWH		79
#define LTRFBASE	80
#define BRWV		95
#define BRWXXX1		111
#define BRWXXX2		127
#define BRWXXX3		143
#define HTRFBASE	144
#define BRWXXX4		159
#define BRWXXX5		175
#define BRWXXX6		191
#define LASTROAD	206
#define BRWXXX7		207
#define POWERBASE	208
#define HPOWER		208
#define VPOWER		209
#define LHPOWER		210
#define LVPOWER		211
#define RAILHPOWERV	221
#define RAILVPOWERH	222
#define LASTPOWER	222
#define UNUSED_TRASH6	223
#define RAILBASE	224
#define HRAIL		224
#define VRAIL		225
#define LHRAIL		226
#define LVRAIL		227
#define HRAILROAD	237
#define VRAILROAD	238
#define LASTRAIL	238
#define ROADVPOWERH	239 /* bogus? */
#define RESBASE		240
#define FREEZ		244
#define HOUSE		249
#define LHTHR		249
#define HHTHR		260
#define RZB		265
#define HOSPITAL	409
#define CHURCH		418
#define COMBASE		423
#define COMCLR		427
#define CZB		436
#define INDBASE		612
#define INDCLR		616
#define LASTIND		620
#define IND1		621
#define IZB		625
#define IND2		641
#define IND3		644
#define IND4		649
#define IND5		650
#define IND6		676
#define IND7		677
#define IND8		686
#define IND9		689
#define PORTBASE	693
#define PORT		698
#define LASTPORT	708
#define AIRPORTBASE	709
#define RADAR		711
#define AIRPORT		716
#define COALBASE	745
#define POWERPLANT	750
#define LASTPOWERPLANT	760
#define FIRESTBASE	761
#define FIRESTATION	765
#define POLICESTBASE	770
#define POLICESTATION	774
#define STADIUMBASE	779
#define STADIUM		784
#define FULLSTADIUM	800
#define NUCLEARBASE	811
#define NUCLEAR		816
#define LASTZONE	826
#define LIGHTNINGBOLT	827
#define HBRDG0		828
#define HBRDG1		829
#define HBRDG2		830
#define HBRDG3		831
#define RADAR0		832
#define RADAR1		833
#define RADAR2		834
#define RADAR3		835
#define RADAR4		836
#define RADAR5		837
#define RADAR6		838
#define RADAR7		839
#define FOUNTAIN	840
#define INDBASE2	844
#define TELEBASE	844
#define TELELAST	851
#define SMOKEBASE	852
#define TINYEXP		860
#define SOMETINYEXP	864
#define LASTTINYEXP	867
#define COALSMOKE1	916
#define COALSMOKE2	920
#define COALSMOKE3	924
#define COALSMOKE4	928
#define FOOTBALLGAME1	932
#define FOOTBALLGAME2	940
#define VBRDG0		948
#define VBRDG1		949
#define VBRDG2		950
#define VBRDG3		951

#define TILE_COUNT	960

/* 
 * These describe the wand values, the object dragged around on the screen.
 */

#define residentialState 0
#define commercialState 1
#define industrialState 2
#define fireState 3
#define queryState 4
#define policeState 5
#define wireState 6
#define dozeState 7
#define rrState 8
#define roadState 9
#define chalkState 10
#define eraserState 11
#define stadiumState 12
#define parkState 13
#define seaportState  14
#define powerState 15
#define nuclearState 16
#define airportState 17
#define networkState 18


#define firstState residentialState
#define lastState networkState

#if 0
#define specialState 16
#define monsterGoalState 17
#define helicopterGoalState 18
#define blackState 19
#define whiteState 20
#define redState 21
#define orangeState 23
#define blueState 24
#define greenState 25
#define brownState 26
#endif


#define STATE_CMD 0
#define STATE_TILES 1
#define STATE_OVERLAYS 2
#define STATE_GRAPHS 3

/* As headers/macros.h has it. */
#define ABS(x)		(((x) < 0) ? (-(x)) : (x))

#define TestBounds(x, y) \
	(((x) >= 0) && ((x) < WORLD_X) && ((y) >= 0) && ((y) < WORLD_Y))

typedef struct SimSprite {
  struct SimSprite *next;
  char *name;
  int type;
  int frame;
  int x, y;
  int width, height;
  int x_offset, y_offset;
  int x_hot, y_hot;
  int orig_x, orig_y;
  int dest_x, dest_y;
  int count, sound_count;
  int dir, new_dir;
  int step, flag, control;
  int turn;
  int accel;
  int speed;
} SimSprite;

/* A point of a chalk line, as X11's XPoint: the first is where the line
 * starts, the rest are steps from the one before. */
typedef struct XPoint {
  short x, y;
} XPoint;

/* A chalk line, as the original's: 52 bytes on the PC and the 3DO. The
 * platform makes, grows and frees it (InkStart, InkAdd, InkErase); the
 * core links it into sim->overlay and reads it in InkInBox. */
typedef struct Ink {
  struct Ink *next;
  int x, y;
  int color;
  int length;
  int maxlength;
  XPoint *points;
  int left, top, right, bottom;
  int last_x, last_y;
} Ink;

/* The original's classes of view. */
#define Editor_Class 0
#define Map_Class 1

/* A view of the map: the fields the core reads or writes. The rest is
 * X11's. The platform keeps w_width, w_height, pan_x and pan_y in step
 * with its camera, as the original's window does. STATE_MANIFEST leaves
 * them out of the state, with title, invalid, updates, tool_x, tool_y,
 * track_info and overlay_mode. */
typedef struct SimView {
  struct SimView *next;
  struct SimSprite *follow;
  char *title;
  short map_state;
  short tool_state;
  short tool_state_save;
  short super_user;
  int visible;
  int invalid;
  int skips;
  int skip;
  int update;
  int updates;
  short tool_x, tool_y;
  int w_width, w_height;
  int pan_x, pan_y;
  int last_x, last_y;
  char *track_info;
  int overlay_mode;
} SimView;

/* The original's struct timeval: a reading of the clock. */
typedef struct SimTime {
  long tv_sec;
  long tv_usec;
} SimTime;

/* As the original's, with CAM not defined. */
typedef struct Sim {
  int editors;
  SimView *editor;
  int maps;
  SimView *map;
  int graphs;
  struct SimGraph *graph;
  int dates;
  struct SimDate *date;
  int sprites;
  SimSprite *sprite;
  struct Ink *overlay;
} Sim;

/* Globals: s_alloc.c */
extern short SMapX, SMapY;
extern short CChr, CChr9;
extern short RoadTotal, RailTotal, FirePop;
extern short ResPop, ComPop, IndPop, TotalPop, LastTotalPop;
extern short ResZPop, ComZPop, IndZPop, TotalZPop;
extern short HospPop, ChurchPop, StadiumPop;
extern short PolicePop, FireStPop;
extern short CoalPop, NuclearPop, PortPop, APortPop;
extern short NeedHosp, NeedChurch;
extern short CrimeAverage, PolluteAverage, LVAverage;
extern QUAD CityTime;
extern short StartingYear;
extern short *Map[WORLD_X];
extern short ResHisMax, Res2HisMax;
extern short ComHisMax, Com2HisMax;
extern short IndHisMax, Ind2HisMax;
extern short CensusChanged;
extern short MessagePort;
extern short MesX, MesY;
extern QUAD RoadSpend, PoliceSpend, FireSpend;
extern QUAD RoadFund, PoliceFund, FireFund;
extern short RoadEffect, PoliceEffect, FireEffect;
extern QUAD TaxFund;
extern short CityTax, TaxFlag;
extern unsigned char tileSynch;
extern Byte *PopDensity[HWLDX];
extern Byte *TrfDensity[HWLDX];
extern Byte *PollutionMem[HWLDX];
extern Byte *LandValueMem[HWLDX];
extern Byte *CrimeMem[HWLDX];
extern Byte *tem[HWLDX];
extern Byte *tem2[HWLDX];
extern Byte *TerrainMem[QWX];
extern Byte *Qtem[QWX];
extern short RateOGMem[SmX][SmY];
extern short FireStMap[SmX][SmY];
extern short PoliceMap[SmX][SmY];
extern short PoliceMapEffect[SmX][SmY];
extern short FireRate[SmX][SmY];
extern short ComRate[SmX][SmY];
extern short STem[SmX][SmY];
extern Ptr terrainBase;
extern Ptr qTemBase;
extern Ptr tem1Base;
extern Ptr tem2Base;
extern Ptr popPtr;
extern Ptr trfPtr;
extern Ptr polPtr;
extern Ptr landPtr;
extern Ptr crimePtr;
extern Ptr auxPopPtr;
extern Ptr auxTrfPtr;
extern Ptr auxPolPtr;
extern Ptr auxLandPtr;
extern Ptr auxCrimePtr;
extern Ptr brettPtr;
extern unsigned short *mapPtr;
extern short *ResHis;
extern short *ComHis;
extern short *IndHis;
extern short *MoneyHis;
extern short *PollutionHis;
extern short *CrimeHis;
extern short *MiscHis;
extern short *PowerMap;

/* Globals: w_stubs.c */
extern QUAD TotalFunds;
extern short PunishCnt;
extern short autoBulldoze, autoBudget;
extern QUAD LastMesTime;
extern short GameLevel;
extern short InitSimLoad;
extern short ScenarioID;
extern short SimSpeed;
extern short SimMetaSpeed;
extern short UserSoundOn;
extern char *CityName;
extern short NoDisasters;
extern short MesNum;
extern short EvalChanged;
extern short flagBlink;

/* Globals: w_tk.c */
extern int sim_timer_token;
extern int sim_timer_idle;
extern int sim_timer_set;
extern int UpdateDelayed;
extern int earthquake_timer_token;
extern int earthquake_timer_set;
extern int earthquake_delay;
extern int NeedRest;

/* Globals: w_budget.c */
extern float roadPercent, policePercent, firePercent;
extern QUAD roadValue, policeValue, fireValue;
extern QUAD roadMaxValue, policeMaxValue, fireMaxValue;
extern int MustDrawCurrPercents, MustDrawBudgetWindow;

/* Globals: w_update.c */
extern short MustUpdateOptions;
extern QUAD LastCityTime, LastCityYear, LastCityMonth;
extern QUAD LastR, LastC, LastI;
extern char *dateStr[12];
extern short MustUpdateFunds;
extern QUAD LastFunds;

/* Globals: s_scan.c */
extern short NewMap;
extern short NewMapFlags[NMAPS];
extern short CCx, CCy, CCx2, CCy2;
extern short PolMaxX, PolMaxY;
extern short CrimeMaxX, CrimeMaxY;
extern QUAD DonDither;

/* Globals: s_power.c */
extern int PowerStackNum;
extern signed char PowerStackX[PWRSTKSIZE], PowerStackY[PWRSTKSIZE];
extern QUAD MaxPower, NumPower;

/* Globals: s_msg.c */
extern QUAD LastCityPop;
extern short LastCategory;
extern short LastPicNum;
extern short autoGo;
extern short HaveLastMessage;
extern char LastMessage[256];

/* Globals: s_eval.c */
extern short EvalValid;
extern short CityYes, CityNo;
extern short ProblemTable[PROBNUM];
extern short ProblemTaken[PROBNUM];
extern short ProblemVotes[PROBNUM];
extern short ProblemOrder[4];
extern QUAD CityPop, deltaCityPop;
extern QUAD CityAssValue;
extern short CityClass;
extern short CityScore, deltaCityScore, AverageCityScore;
extern short TrafficAverage;

/* Globals: w_graph.c */
extern short NewGraph;
extern short Graph10Max, Graph120Max;

/* Globals: w_eval.c */
extern char *cityClassStr[6];
extern char *cityLevelStr[3];
extern char *probStr[10];

/* Globals: s_traf.c */
extern short PosStackN, SMapXStack[], SMapYStack[];
extern short LDir;
extern short Zsource;
extern short TrafMaxX, TrafMaxY;

/* Globals: w_sprite.c */
extern short CrashX, CrashY;
extern int absDist;
extern short Cycle;
extern SimSprite *GlobalSprites[OBJN];
extern SimSprite *FreeSprites;

/* Globals: sim.c */
extern Sim *sim;
extern int sim_delay;
extern int sim_loops;
extern int heat_steps;
extern SimTime start_time, now_time, beat_time;
extern char *CityFileName;
extern int Startup;
extern int StartupGameLevel;
extern char *StartupName;
extern int TilesAnimated;
extern int sim_skips;
extern int sim_skip;
extern int sim_paused;
extern int sim_paused_speed;
extern int DoAnimation;
extern int DoMessages;
extern int DoNotices;

/* Globals: s_sim.c */
extern short ValveFlag;
extern short CrimeRamp, PolluteRamp;
extern short RValve, CValve, IValve;
extern short ResCap, ComCap, IndCap;
extern short CashFlow;
extern float EMarket;
extern short DisasterEvent;
extern short DisasterWait;
extern short ScoreType;
extern short ScoreWait;
extern short PwrdZCnt;
extern short unPwrdZCnt;
extern short NewPower; /* post */
extern short AvCityTax;
extern short Scycle;
extern short Fcycle;
extern short Spdcycle;
extern short DoInitialEval;
extern short MeltX, MeltY;

/* Globals: w_sound.c */
extern int SoundInitialized;
extern short Dozing;

/* Globals: s_disast.c */
extern short ShakeNow;
extern short FloodCnt;
extern short FloodX, FloodY;

/* rand.c */
int sim_rand(void);
void sim_srand(unsigned int seed);

/* s_sim.c */
void SimFrame(void);
void Simulate(int mod16);
void DoSimInit(void);
void InitSimMemory(void);
void SimLoadInit(void);
void SetCommonInits(void);
void SetValves(void);
void TakeCensus(void);
void Take2Census(void);
void CollectTax(void);
void UpdateFundEffects(void);
void DecTrafficMem(void);
void DecROGMem(void);
void MapScan(int x1, int x2);
void DoRail(void);
void DoRadTile(void);
void DoRoad(void);
int DoBridge(void);
int GetBoatDis(void);
void DoFire(void);
void FireZone(int Xloc, int Yloc, int ch);
void ClearCensus(void);
void RepairZone(short ZCent, short zsize);
void DoSPZone(short PwrOn);
void DrawStadium(int z);
void DoAirport(void);
void CoalSmoke(int mx, int my);
void DoMeltdown(int SX, int SY);
void DoNilPower(void);
short Rand(short range);
int Rand16(void);
int Rand16Signed(void);
void RandomlySeedRand(void);
void SeedRand(int seed);

/* s_alloc.c */
void initMapArrays(void);

/* w_stubs.c */
Ptr NewPtr(int size);
void Spend(int dollars);
void SetFunds(int dollars);
QUAD TickCount(void);

/* w_util.c */
void makeDollarDecimalStr(char *numStr, char *dollarStr);
void Pause(void);
void Resume(void);
void setSpeed(short speed);
void setSkips(int skips);
void SetGameLevelFunds(short level);
void SetGameLevel(short level);
void UpdateGameLevel(void);
void setCityName(char *name);
void setAnyCityName(char *name);
void SetYear(int year);
void DoNewGame(void);
void DoSetMapState(SimView *view, short state);
int CurrentYear(void);
void DoPopUpMessage(char *msg);

/* w_tk.c */
void StartMicropolisTimer(void);
void StopMicropolisTimer(void);
void Kick(void);
void StopEarthquake(void);
void DoEarthQuake(void);
void InvalidateEditors(void);
void InvalidateMaps(void);
void RedrawMaps(void);
void RedrawEditors(void);
void MicropolisTimerProc(void);
void ReallyStartMicropolisTimer(void);
void DelayedUpdate(void);

/* w_graph.c */
void ChangeCensus(void);
void graphDoer(void);
void InitGraphMax(void);

/* w_budget.c */
void InitFundingLevel(void);
void DoBudget(void);
void DoBudgetFromMenu(void);
void DoBudgetNow(int fromMenu);
void drawBudgetWindow(void);
void ReallyDrawBudgetWindow(void);
void drawCurrPercents(void);
void ReallyDrawCurrPercents(void);
void UpdateBudgetWindow(void);
void UpdateBudget(void);
void ShowBudgetWindowAndStartWaiting(void);
void SetBudget(char *flowStr, char *previousStr,
               char *currentStr, char *collectedStr, short tax);
void SetBudgetValues(char *roadGot, char *roadWant,
                     char *policeGot, char *policeWant,
                     char *fireGot, char *fireWant);

/* s_eval.c */
void CityEvaluation(void);
void EvalInit(void);
void GetAssValue(void);
void DoPopNum(void);
void DoProblems(void);
void VoteProblems(void);
int AverageTrf(void);
int GetUnemployment(void);
int GetFire(void);
void GetScore(void);
void DoVotes(void);

/* w_eval.c */
void doScoreCard(void);
void ChangeEval(void);
void scoreDoer(void);
void SetEvaluation(char *changed, char *score,
                   char *ps0, char *ps1, char *ps2, char *ps3,
                   char *pv0, char *pv1, char *pv2, char *pv3,
                   char *pop, char *delta, char *assessed_dollars,
                   char *cityclass, char *citylevel,
                   char *goodyes, char *goodno, char *title);

/* w_update.c */
void DoUpdateHeads(void);
void UpdateEditors(void);
void UpdateMaps(void);
void UpdateGraphs(void);
void UpdateEvaluation(void);
void UpdateHeads(void);
void doTimeStuff(void);
void updateDate(void);
void showValves(void);
void drawValve(void);
void SetDemand(double r, double c, double i);
void updateOptions(void);
void UpdateOptionsMenu(int options);
void UpdateFunds(void);
void ReallyUpdateFunds(void);

/* s_scan.c */
void FireAnalysis(void);
void PopDenScan(void);
int GetPDen(int Ch9);
void PTLScan(void);
int GetPValue(int loc);
int GetDisCC(int x, int y);
void CrimeScan(void);
void SmoothTerrain(void);
void DoSmooth(void);
void DoSmooth2(void);
void ClrTemArray(void);
void SmoothFSMap(void);
void SmoothPSMap(void);
void DistIntMarket(void);

/* g_ani.c */
void animateTiles(void);

/* w_resrc.c */
void GetIndString(char *str, int id, short num);

/* s_disast.c */
void DoDisasters(void);
void ScenarioDisaster(void);
void MakeMeltdown(void);
void FireBomb(void);
void MakeEarthquake(void);
void SetFire(void);
void MakeFire(void);
int Vunerable(int tem);
void MakeFlood(void);
void DoFlood(void);

/* s_zone.c */
void DoZone(void);
void DoHospChur(void);
void SetSmoke(int ZonePower);
void DoIndustrial(int ZonePwrFlg);
void DoCommercial(int ZonePwrFlg);
void DoResidential(int ZonePwrFlg);
void MakeHosp(void);
int GetCRVal(void);
void DoResIn(int pop, int value);
void DoComIn(int pop, int value);
void DoIndIn(int pop, int value);
void IncROG(int amount);
void DoResOut(int pop, int value);
void DoComOut(int pop, int value);
void DoIndOut(int pop, int value);
int RZPop(int Ch9);
int CZPop(int Ch9);
int IZPop(int Ch9);
void BuildHouse(int value);
void ResPlop(int Den, int Value);
void ComPlop(int Den, int Value);
void IndPlop(int Den, int Value);
int EvalLot(int x, int y);
void ZonePlop(int base);
int EvalRes(int traf);
int EvalCom(int traf);
int EvalInd(int traf);
int DoFreePop(void);
int SetZPower(void);

/* s_gen.c */
extern short XStart, YStart, MapX, MapY;
extern short Dir, LastDir;
extern int TreeLevel;
extern int LakeLevel;
extern int CurveLevel;
extern int CreateIsland;
int ERand(short limit);
void GenerateNewCity(void);
void GenerateSomeCity(int r);
void GenerateMap(int r);
void ClearMap(void);
void ClearUnnatural(void);
void MakeNakedIsland(void);
void MakeIsland(void);
void MakeLakes(void);
void GetRandStart(void);
void MoveMap(short dir);
void TreeSplash(short xloc, short yloc);
void DoTrees(void);
void SmoothRiver(void);
int IsTree(int cell);
void SmoothTrees(void);
void DoRivers(void);
void DoBRiv(void);
void DoSRiv(void);
void PutOnMap(short Mchar, short Xoff, short Yoff);
void BRivPlop(void);
void SRivPlop(void);
void SmoothWater(void);

/* s_power.c */
int MoveMapSim(short MDir);
short TestForCond(short TFDir);
void DoPowerScan(void);
void PushPowerStack(void);
void PullPowerStack(void);

/* s_msg.c */
void SendMessages(void);
void CheckGrowth(void);
void DoScenarioScore(int type);
void doMessage(void);
void SetMessageField(char *str);
void DoLoseGame(void);
void DoWinGame(void);
void ClearMes(void);
int SendMes(int Mnum);
void SendMesAt(short Mnum, short x, short y);

/* s_traf.c */
int MakeTraf(int Zt);
void SetTrafMem(void);
void PushPos(void);
void PullPos(void);
int FindPRoad(void);
int FindPTele(void);
int TryDrive(void);
int TryGo(int z);
int GetFromMap(int x);
int DriveDone(void);
int RoadTest(int x);

/* w_sprite.c */
SimSprite *NewSprite(char *name, int type, int x, int y);
void InitSprite(SimSprite *sprite, int x, int y);
void DestroyAllSprites(void);
void DestroySprite(SimSprite *sprite);
SimSprite *GetSprite(int type);
SimSprite *MakeSprite(int type, int x, int y);
SimSprite *MakeNewSprite(int type, int x, int y);
short GetChar(int x, int y);
short TurnTo(int p, int d);
int TryOther(int Tpoo, int Told, int Tnew);
short SpriteNotInBounds(SimSprite *sprite);
short GetDir(int orgX, int orgY, int desX, int desY);
int GetDis(int x1, int y1, int x2, int y2);
int CheckSpriteCollision(SimSprite *s1, SimSprite *s2);
void MoveObjects(void);
void DoTrainSprite(SimSprite *sprite);
void DoCopterSprite(SimSprite *sprite);
void DoAirplaneSprite(SimSprite *sprite);
void DoShipSprite(SimSprite *sprite);
void MakeAirCrash(void);
void DoMonsterSprite(SimSprite *sprite);
void DoTornadoSprite(SimSprite *sprite);
void DoExplosionSprite(SimSprite *sprite);
void DoBusSprite(SimSprite *sprite);
int CanDriveOn(int x, int y);
void ExplodeSprite(SimSprite *sprite);
int checkWet(int x);
void Destroy(int ox, int oy);
void OFireZone(int Xloc, int Yloc, int ch);
void StartFire(int x, int y);
void GenerateTrain(int x, int y);
void GenerateBus(int x, int y);
void GenerateShip(void);
void MakeShipHere(int x, int y);
void MakeMonster(void);
void MonsterHere(int x, int y);
void GenerateCopter(int x, int y);
void GeneratePlane(int x, int y);
void MakeTornado(void);
void MakeExplosion(int x, int y);
void MakeExplosionAt(int x, int y);

/* w_sound.c */
void InitializeSound(void);
void MakeSound(char *channel, char *id);
void MakeSoundOn(SimView *view, char *channel, char *id);
void ShutDownSound(void);
void StartBulldozer(void);
void StopBulldozer(void);
void SoundOff(void);
void DoStartSound(char *channel, char *id);
void DoStopSound(char *id);

/* w_keys.c */
void ResetLastKeys(void);

/* s_fileio.c */
void _swap_shorts(short *buf, int len);
void _swap_longs(long *buf, int len);
void _half_swap_longs(long *buf, int len);
int _load_short(short *buf, int len, void *f);
int _load_long(long *buf, int len, void *f);
int _save_short(short *buf, int len, void *f);
int _save_long(long *buf, int len, void *f);
int _load_file(char *filename, char *dir);
int loadFile(char *filename);
int saveFile(char *filename);
void LoadScenario(short s);
void DidLoadScenario(void);
int LoadCity(char *filename);
void DidLoadCity(void);
void DidntLoadCity(char *msg);
void SaveCity(void);
void DoSaveCityAs(void);
void DidSaveCity(void);
void DidntSaveCity(char *msg);
void SaveCityAs(char *filename);

/* s_init.c */
void InitWillStuff(void);
void ResetMapState(void);
void ResetEditorState(void);

/* w_stubs.c */
void InitGame(void);
void GameStarted(void);
void DoPlayNewCity(void);
void DoReallyStartGame(void);
void DoStartLoad(void);
void DoStartScenario(int scenario);

/* w_tool.c */
extern int OverRide;
extern int PendingTool;
extern int PendingX;
extern int PendingY;
extern int Players;
extern int Expensive;
extern QUAD CostOf[];
extern short toolSize[];
short checkBigZone(short id, short *deltaHPtr, short *deltaVPtr);
int tally(short tileValue);
short checkSize(short temp);
void put3x3Rubble(short x, short y);
void put4x4Rubble(short x, short y);
void put6x6Rubble(short x, short y);
void DidTool(SimView *view, char *name, short x, short y);
int bulldozer_tool(SimView *view, short x, short y);
void setWandState(SimView *view, short state);
int putDownPark(SimView *view, short mapH, short mapV);
int putDownNetwork(SimView *view, short mapH, short mapV);
void check3x3border(short xMap, short yMap);
int check3x3(SimView *view, short mapH, short mapV, short base, short tool);
void check4x4border(short xMap, short yMap);
short check4x4(SimView *view, short mapH, short mapV,
	       short base, short aniFlag, short tool);
void check6x6border(short xMap, short yMap);
short check6x6(SimView *view, short mapH, short mapV, short base, short tool);
int getDensityStr(short catNo, short mapH, short mapV);
void doZoneStatus(short mapH, short mapV);
void DoShowZoneStatus(char *str, char *s0, char *s1, char *s2, char *s3,
		      char *s4, int x, int y);
void DoSetWandState(SimView *view, short state);
int query_tool(SimView *view, short x, short y);
int road_tool(SimView *view, short x, short y);
int rail_tool(SimView *view, short x, short y);
int wire_tool(SimView *view, short x, short y);
int park_tool(SimView *view, short x, short y);
int residential_tool(SimView *view, short x, short y);
int commercial_tool(SimView *view, short x, short y);
int industrial_tool(SimView *view, short x, short y);
int police_dept_tool(SimView *view, short x, short y);
int fire_dept_tool(SimView *view, short x, short y);
int stadium_tool(SimView *view, short x, short y);
int coal_power_plant_tool(SimView *view, short x, short y);
int nuclear_power_plant_tool(SimView *view, short x, short y);
int seaport_tool(SimView *view, short x, short y);
int airport_tool(SimView *view, short x, short y);
int network_tool(SimView *view, short x, short y);
int ChalkTool(SimView *view, short x, short y, short color, short first);
void ChalkStart(SimView *view, int x, int y, int color);
void ChalkTo(SimView *view, int x, int y);
int EraserTool(SimView *view, short x, short y, short first);
int InkInBox(Ink *ink, int left, int top, int right, int bottom);
void EraserStart(SimView *view, int x, int y);
void EraserTo(SimView *view, int x, int y);
int do_tool(SimView *view, short state, short x, short y, short first);
int current_tool(SimView *view, short x, short y, short first);
void DoTool(SimView *view, short tool, short x, short y);
void ToolDown(SimView *view, int x, int y);
void ToolUp(SimView *view, int x, int y);
void ToolDrag(SimView *view, int px, int py);

/* w_con.c */
extern short _RoadTable[16];
extern short _RailTable[16];
extern short _WireTable[16];
int ConnecTile(short x, short y, short *TileAdrPtr, short Command);
int _LayDoze(int x, int y, short *TileAdrPtr);
int _LayRoad(int x, int y, short *TileAdrPtr);
int _LayRail(int x, int y, short *TileAdrPtr);
int _LayWire(int x, int y, short *TileAdrPtr);
void _FixZone(int x, int y, short *TileAdrPtr);
void _FixSingle(int x, int y, short *TileAdrPtr);

/* w_x.c */
Sim *MakeNewSim(void);
SimView *InitNewView(SimView *view, char *title, int class, int w, int h);
void UpdateFlush(void);

/* w_editor.c */
void DoNewEditor(SimView *view);
void DoUpdateEditor(SimView *view);

/* w_map.c */
void DoNewMap(SimView *view);
int DoUpdateMap(SimView *view);

/* sim.c */
void sim_init(void);
void sim_update(void);
void sim_update_editors(void);
void sim_update_maps(void);
void sim_update_graphs(void);
void sim_update_budgets(void);
void sim_update_evaluations(void);
void sim_loop(int doSim);

/* g_smmaps.c */
extern int DynamicData[32];

/* w_sim.c */
#include "w_sim.h"

#endif
