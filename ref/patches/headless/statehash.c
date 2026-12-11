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
 *
 * hl_dump_state walks the same list and also writes each value as a
 * "name value" line (tests/harness/README.md, "Dump tool"), so a dump
 * holds exactly what the hash covers, in the same order.
 */

#include <stdio.h>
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

/* Dump state: the file, and the name and indices of the value being
   hashed. ni < 0 means no index; nj < 0 means one index. */
static FILE *dump_fp = NULL;
static const char *nm = "";
static const char *npre = "";
static long ni = -1, nj = -1;

static void name(const char *n, long i, long j)
{
  nm = n; ni = i; nj = j;
}

/* Names cost nothing unless a dump is being written: the hash runs
   every frame, and under the ARMulator a call per value doubles it. */
#define NM(n, i, j) (dump_fp != NULL ? name(n, i, j) : (void)0)

/* Writes one value: signed, at the width it was hashed with. */
static void dump(long v)
{
  const char *n = nm;
  if (!strncmp(n, "sp->", 4)) n += 4;
  fprintf(dump_fp, "%s%s", npre, n);
  if (ni >= 0) fprintf(dump_fp, "[%ld]", ni);
  if (nj >= 0) fprintf(dump_fp, "[%ld]", nj);
  fprintf(dump_fp, " %ld\n", v);
}

static void h8(unsigned int v)
{
  unsigned char b[1];
  b[0] = (unsigned char)(v & 0xff);
  H = hl_hash_bytes(H, b, 1);
  if (dump_fp != NULL) dump((long)b[0]);
}

static void h16(int v)
{
  unsigned char b[2];
  b[0] = (unsigned char)((v >> 8) & 0xff);
  b[1] = (unsigned char)(v & 0xff);
  H = hl_hash_bytes(H, b, 2);
  if (dump_fp != NULL) dump((long)(short)((b[0] << 8) | b[1]));
}

static void h32(unsigned long v)
{
  unsigned char b[4];
  b[0] = (unsigned char)((v >> 24) & 0xff);
  b[1] = (unsigned char)((v >> 16) & 0xff);
  b[2] = (unsigned char)((v >> 8) & 0xff);
  b[3] = (unsigned char)(v & 0xff);
  H = hl_hash_bytes(H, b, 4);
  if (dump_fp != NULL) {
    v &= 0xffffffffUL;
    dump(v >= 0x80000000UL ? -(long)(0xffffffffUL - v) - 1 : (long)v);
  }
}

static void hfloat(float f)
{
  unsigned long u;
  memcpy(&u, &f, 4);
  h32(u);
}

static void hbytemap(const char *n, Byte **m, int w, int h)
{
  int x, y;
  for (x = 0; x < w; x++)
    for (y = 0; y < h; y++) {
      NM(n, x, y);
      h8(m[x][y]);
    }
}

/* n shorts; a 2-D array [n / cols][cols] when cols > 0. */
static void hshorts(const char *n, short *p, int cnt, int cols)
{
  int i;
  for (i = 0; i < cnt; i++) {
    if (cols > 0) NM(n, i / cols, i % cols);
    else NM(n, i, -1);
    h16(p[i]);
  }
}

#define S(v) (NM(#v, -1, -1), h16(v))
#define L(v) (NM(#v, -1, -1), h32((unsigned long)(v)))
#define HB(m, w, h) hbytemap(#m, m, w, h)
#define HS(p, cnt) hshorts(#p, p, cnt, 0)
#define HS2(a) hshorts(#a, &a[0][0], SmX * SmY, SmY)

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
      NM("Map", x, y), h16(Map[x][y]);
  HB(PopDensity, HWLDX, HWLDY);
  HB(TrfDensity, HWLDX, HWLDY);
  HB(PollutionMem, HWLDX, HWLDY);
  HB(LandValueMem, HWLDX, HWLDY);
  HB(CrimeMem, HWLDX, HWLDY);
  HB(tem, HWLDX, HWLDY);
  HB(tem2, HWLDX, HWLDY);
  HB(TerrainMem, QWX, QWY);
  HB(Qtem, QWX, QWY);
  HS2(RateOGMem);
  HS2(FireStMap);
  HS2(PoliceMap);
  HS2(PoliceMapEffect);
  HS2(ComRate);
  HS2(FireRate);
  HS2(STem);
  HS(PowerMap, POWERMAPLEN / 2);

  /* Histories. */
  HS(ResHis, HISTLEN / 2);
  HS(ComHis, HISTLEN / 2);
  HS(IndHis, HISTLEN / 2);
  HS(MoneyHis, HISTLEN / 2);
  HS(PollutionHis, HISTLEN / 2);
  HS(CrimeHis, HISTLEN / 2);
  HS(MiscHis, MISCHISTLEN / 2);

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
  NM("roadPercent", -1, -1); hfloat(roadPercent);
  NM("policePercent", -1, -1); hfloat(policePercent);
  NM("firePercent", -1, -1); hfloat(firePercent);

  /* Demand. */
  S(RValve); S(CValve); S(IValve); S(ResCap); S(ComCap); S(IndCap);

  /* Evaluation. */
  S(CityScore); S(deltaCityScore); S(ScoreType); S(ScoreWait);
  S(CityClass); S(CityYes); S(CityNo);
  HS(ProblemTable, PROBNUM);
  HS(ProblemVotes, PROBNUM);
  HS(ProblemOrder, 4);
  HS(ProblemTaken, PROBNUM);         /* read by BUG-001 */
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
    NM("PowerStackX", x, -1);
    h8((unsigned char)PowerStackX[x]);  /* plain char: hash the byte */
    NM("PowerStackY", x, -1);
    h8((unsigned char)PowerStackY[x]);
  }
  S(PosStackN);
  HS(SMapXStack, MAXDIS_ + 1);
  HS(SMapYStack, MAXDIS_ + 1);

  /* Sprites. */
  /* sim.h also declares PdestX/Y, CdestX/Y, CopFltCnt, GodCnt, GdestX/Y,
     GorgX/Y, GodControl, CopControl and SpriteX/YOffset, but nothing in
     the pinned source defines them (Mac leftovers), so they are not state. */
  S(Cycle);
  x = 0;
  for (sp = sim->sprite; sp != NULL; sp = sp->next) {
    static char pre[24];
    sprintf(pre, "sprite[%d].", x++);
    npre = pre;
    L(sp->type); L(sp->frame); L(sp->x); L(sp->y);
    L(sp->width); L(sp->height); L(sp->x_offset); L(sp->y_offset);
    L(sp->x_hot); L(sp->y_hot); L(sp->orig_x); L(sp->orig_y);
    L(sp->dest_x); L(sp->dest_y); L(sp->count); L(sp->sound_count);
    L(sp->dir); L(sp->new_dir); L(sp->step); L(sp->flag);
    L(sp->control); L(sp->turn); L(sp->accel); L(sp->speed);
  }
  npre = "";

  /* Tile animation and display-coupled state the simulation reads. */
  NM("tileSynch", -1, -1); h8(tileSynch); L(TilesAnimated); S(flagBlink);
  L(sim_delay); L(sim_skips); L(sim_skip); L(sim_paused);
  L(sim_paused_speed); L(heat_steps); L(heat_flow); L(heat_rule);
  L(NeedRest); L(PendingTool); L(PendingX); L(PendingY);
  L(TreeLevel); L(LakeLevel); L(CurveLevel); L(CreateIsland);
  S(NewMap); S(NewGraph); S(ValveFlag); S(MustUpdateFunds);
  S(MustUpdateOptions); S(CensusChanged); S(EvalChanged);
  HS(NewMapFlags, NMAPS);

  /* UI call log so far. */
  L(hl_calllog_hash);

  return H;
}

/* The state hash, also writing every value it covers to fp. */
unsigned long hl_dump_state(FILE *fp)
{
  unsigned long h;
  dump_fp = fp;
  h = hl_hash_state();
  dump_fp = NULL;
  fprintf(fp, "# hash %08lx\n", h);
  return h;
}
