/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Headless reference: PROVISIONAL state hash for M0a.
 *
 * Part of the reviewed patch layer (ref/patches/README.md).
 *
 * This is not the state manifest. tests/STATE_MANIFEST, generated from
 * ctags in M0b, replaces this hand-written list. M0a only needs a hash
 * strong enough to show that repeated runs, and the gcc/clang x -O0/-O2
 * builds, agree.
 *
 * Every value is fed to the hash in canonical big-endian form at its
 * declared width (short = 2 bytes, QUAD/int = 4, float = its IEEE bits),
 * never as raw memory. The hash is 32-bit FNV-1a.
 */

#include <string.h>
#include "sim.h"
#include "headless.h"

/* Globals the pinned source defines but sim.h does not declare. */
extern short Spdcycle, Fcycle, Scycle, AvCityTax, NewPower;
extern short PosStackN, SMapXStack[], SMapYStack[];
extern short Cycle;
extern short ProblemTaken[], EvalValid, AverageCityScore, CashFlow;
extern QUAD LastCityPop;
extern char PowerStackX[], PowerStackY[];
extern QUAD DonDither;
extern short specialBase;
extern int sim_loops;
extern unsigned QUAD ref_rand_next;   /* rand.c `next`, renamed at build */

#define MAXDIS_ 30                    /* s_traf.c: MAXDIS */

unsigned long hl_calllog_hash = 2166136261UL;

unsigned long hl_hash_bytes(unsigned long h, const unsigned char *p,
                            unsigned long n)
{
  while (n--) {
    h ^= *p++;
    h = (h * 16777619UL) & 0xffffffffUL;
  }
  return h;
}

static unsigned long H;

static void h8(unsigned int v)
{
  unsigned char b[1];
  b[0] = (unsigned char)(v & 0xff);
  H = hl_hash_bytes(H, b, 1);
}

static void h16(int v)
{
  unsigned char b[2];
  b[0] = (unsigned char)((v >> 8) & 0xff);
  b[1] = (unsigned char)(v & 0xff);
  H = hl_hash_bytes(H, b, 2);
}

static void h32(unsigned long v)
{
  unsigned char b[4];
  b[0] = (unsigned char)((v >> 24) & 0xff);
  b[1] = (unsigned char)((v >> 16) & 0xff);
  b[2] = (unsigned char)((v >> 8) & 0xff);
  b[3] = (unsigned char)(v & 0xff);
  H = hl_hash_bytes(H, b, 4);
}

static void hfloat(float f)
{
  unsigned long u;
  memcpy(&u, &f, 4);
  h32(u);
}

static void hbytemap(Byte **m, int w, int h)
{
  int x, y;
  for (x = 0; x < w; x++)
    for (y = 0; y < h; y++)
      h8(m[x][y]);
}

static void hshorts(short *p, int n)
{
  int i;
  for (i = 0; i < n; i++) h16(p[i]);
}

#define S(v) h16(v)
#define L(v) h32((unsigned long)(v))

unsigned long hl_hash_state(void)
{
  int x, y;
  SimSprite *sp;

  H = 2166136261UL;

  /* Frame, phase, speed counters and the generator. */
  L(sim_loops); S(Spdcycle); S(Fcycle); S(Scycle); L(ref_rand_next);
  L(CityTime); S(StartingYear);

  /* Main map and overlays. */
  for (x = 0; x < WORLD_X; x++)
    for (y = 0; y < WORLD_Y; y++)
      S(Map[x][y]);
  hbytemap(PopDensity, HWLDX, HWLDY);
  hbytemap(TrfDensity, HWLDX, HWLDY);
  hbytemap(PollutionMem, HWLDX, HWLDY);
  hbytemap(LandValueMem, HWLDX, HWLDY);
  hbytemap(CrimeMem, HWLDX, HWLDY);
  hbytemap(tem, HWLDX, HWLDY);
  hbytemap(tem2, HWLDX, HWLDY);
  hbytemap(TerrainMem, QWX, QWY);
  hbytemap(Qtem, QWX, QWY);
  hshorts(&RateOGMem[0][0], SmX * SmY);
  hshorts(&FireStMap[0][0], SmX * SmY);
  hshorts(&PoliceMap[0][0], SmX * SmY);
  hshorts(&PoliceMapEffect[0][0], SmX * SmY);
  hshorts(&ComRate[0][0], SmX * SmY);
  hshorts(&FireRate[0][0], SmX * SmY);
  hshorts(&STem[0][0], SmX * SmY);
  hshorts(PowerMap, POWERMAPLEN / 2);

  /* Histories. */
  hshorts(ResHis, HISTLEN / 2);
  hshorts(ComHis, HISTLEN / 2);
  hshorts(IndHis, HISTLEN / 2);
  hshorts(MoneyHis, HISTLEN / 2);
  hshorts(PollutionHis, HISTLEN / 2);
  hshorts(CrimeHis, HISTLEN / 2);
  hshorts(MiscHis, MISCHISTLEN / 2);

  /* Census, zones and averages. */
  S(SMapX); S(SMapY); S(CChr); S(CChr9);
  S(RoadTotal); S(RailTotal); S(FirePop);
  S(ResPop); S(ComPop); S(IndPop); S(TotalPop); S(LastTotalPop);
  S(ResZPop); S(ComZPop); S(IndZPop); S(TotalZPop);
  S(HospPop); S(ChurchPop); S(StadiumPop); S(PolicePop); S(FireStPop);
  S(CoalPop); S(NuclearPop); S(PortPop); S(APortPop);
  S(NeedHosp); S(NeedChurch);
  S(CrimeAverage); S(PolluteAverage); S(LVAverage); S(TrafficAverage);
  S(ResHisMax); S(ComHisMax); S(IndHisMax);
  S(Res2HisMax); S(Com2HisMax); S(Ind2HisMax);
  S(Graph10Max); S(Graph120Max);
  S(PwrdZCnt); S(unPwrdZCnt); S(NewPower);
  L(CityPop); L(deltaCityPop); L(CityAssValue);

  /* Money and budget. */
  L(TotalFunds); S(CashFlow); S(CityTax); S(TaxFlag); S(AvCityTax);
  L(TaxFund); L(RoadFund); L(PoliceFund); L(FireFund);
  L(RoadSpend); L(PoliceSpend); L(FireSpend);
  L(roadMaxValue); L(policeMaxValue); L(fireMaxValue);
  S(RoadEffect); S(PoliceEffect); S(FireEffect);
  hfloat(roadPercent); hfloat(policePercent); hfloat(firePercent);

  /* Demand. */
  S(RValve); S(CValve); S(IValve); S(ResCap); S(ComCap); S(IndCap);

  /* Evaluation. */
  S(CityScore); S(deltaCityScore); S(ScoreType); S(ScoreWait);
  S(CityClass); S(CityYes); S(CityNo);
  hshorts(ProblemTable, PROBNUM);
  hshorts(ProblemVotes, PROBNUM);
  hshorts(ProblemOrder, 4);
  hshorts(ProblemTaken, PROBNUM);         /* read by BUG-001 */
  S(EvalValid); S(AverageCityScore); L(LastCityPop);

  /* Settings and game state. */
  S(GameLevel); S(ScenarioID); S(SimSpeed); S(SimMetaSpeed);
  S(NoDisasters); S(autoBulldoze); S(autoBudget); S(autoGo);
  S(UserSoundOn); L(DoAnimation); L(DoMessages); L(DoNotices);
  S(InitSimLoad); S(DoInitialEval); S(PunishCnt); S(Dozing);
  S(specialBase); L(Startup); L(StartupGameLevel);

  /* Disasters and scenario. */
  S(ShakeNow); S(DisasterEvent); S(DisasterWait);
  S(FloodX); S(FloodY); S(CrashX); S(CrashY); S(MeltX); S(MeltY);

  /* Messages. */
  S(MesX); S(MesY); S(MesNum); S(MessagePort); L(LastMesTime);
  S(HaveLastMessage);

  /* Scan and traffic scratch state. */
  S(PolMaxX); S(PolMaxY); S(TrafMaxX); S(TrafMaxY);
  S(CrimeMaxX); S(CrimeMaxY); S(CCx); S(CCy); S(Zsource);
  L(PowerStackNum); L(absDist); L(DonDither);
  for (x = 0; x < PWRSTKSIZE; x++) {
    h8((unsigned char)PowerStackX[x]);  /* plain char: hash the byte */
    h8((unsigned char)PowerStackY[x]);
  }
  S(PosStackN);
  hshorts(SMapXStack, MAXDIS_ + 1);
  hshorts(SMapYStack, MAXDIS_ + 1);

  /* Sprites. */
  /* sim.h also declares PdestX/Y, CdestX/Y, CopFltCnt, GodCnt, GdestX/Y,
     GorgX/Y, GodControl, CopControl and SpriteX/YOffset, but nothing in
     the pinned source defines them (Mac leftovers), so they are not state. */
  S(Cycle);
  for (sp = sim->sprite; sp != NULL; sp = sp->next) {
    L(sp->type); L(sp->frame); L(sp->x); L(sp->y);
    L(sp->width); L(sp->height); L(sp->x_offset); L(sp->y_offset);
    L(sp->x_hot); L(sp->y_hot); L(sp->orig_x); L(sp->orig_y);
    L(sp->dest_x); L(sp->dest_y); L(sp->count); L(sp->sound_count);
    L(sp->dir); L(sp->new_dir); L(sp->step); L(sp->flag);
    L(sp->control); L(sp->turn); L(sp->accel); L(sp->speed);
  }

  /* Tile animation and display-coupled state the simulation reads. */
  h8(tileSynch); L(TilesAnimated); S(flagBlink);
  L(sim_delay); L(sim_skips); L(sim_skip); L(sim_paused);
  L(sim_paused_speed); L(heat_steps); L(heat_flow); L(heat_rule);
  L(NeedRest); L(PendingTool); L(PendingX); L(PendingY);
  L(TreeLevel); L(LakeLevel); L(CurveLevel); L(CreateIsland);
  S(NewMap); S(NewGraph); S(ValveFlag); S(MustUpdateFunds);
  S(MustUpdateOptions); S(CensusChanged); S(EvalChanged);
  hshorts(NewMapFlags, NMAPS);

  /* UI call log so far. */
  L(hl_calllog_hash);

  return H;
}
