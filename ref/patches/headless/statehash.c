/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Headless reference: the state hash, checksum format 1.
 *
 * Part of the reviewed patch layer (ref/patches/README.md).
 *
 * tests/STATE_MANIFEST says what is hashed, in which order, and defines
 * the canonical words and the hash. statelist.h is that list as macro
 * calls (tools/fmap/manifest.py); this file only gives the macros meaning.
 *
 * hl_dump_state walks the same list and also writes each value as a
 * "name value" line (tests/harness/README.md, "Dump tool"), so a dump
 * holds exactly what the hash covers, in the same order.
 */

#include <stdio.h>
#include <string.h>
#include "sim.h"
#include "headless.h"

/* Globals the pinned source defines but sim.h does not declare. ST_VAL
   and the array macros check each one's width against the manifest. */
extern short Spdcycle, Fcycle, Scycle, AvCityTax, NewPower;
extern short PosStackN, SMapXStack[], SMapYStack[], LDir;
extern short Cycle;
extern short ProblemTaken[], EvalValid, AverageCityScore, CashFlow;
extern QUAD LastCityPop;
extern char PowerStackX[], PowerStackY[];
extern QUAD DonDither, MaxPower, NumPower;
extern int sim_loops;
extern unsigned QUAD ref_rand_next;   /* rand.c `next`, renamed at build */
extern short CrimeRamp, PolluteRamp, CCx2, CCy2, FloodCnt;
extern short LastCategory, LastPicNum;
extern char LastMessage[];
extern short MapX, MapY, Dir, LastDir, XStart, YStart;
extern float EMarket;
extern int roadValue, policeValue, fireValue;
extern int MustDrawBudgetWindow, MustDrawCurrPercents;
extern int earthquake_timer_set, sim_timer_idle, sim_timer_set;
extern SimSprite *GlobalSprites[];

unsigned long hl_calllog_hash = 2166136261UL;

/* FNV-1a over bytes: the call log's hash. */
unsigned long hl_hash_bytes(unsigned long h, const unsigned char *p,
                            unsigned long n)
{
  while (n--) {
    h ^= *p++;
    h = (h * 16777619UL) & 0xffffffffUL;
  }
  return h;
}

/* The manifest's hash step: h * 9225 as two shifted adds. long is 32
   bits on every build (checked below), so nothing needs masking. */
#define STEP(h, w) \
  ((h) = (((h) << 5) | ((h) >> 27)) ^ (w), \
   (h) += (h) << 3, (h) += (h) << 10)
typedef char long_is_32_bits[sizeof(long) == 4 ? 1 : -1];

static unsigned long H;

/* Dump state: the file, and what comes before each name. */
static FILE *dump_fp = NULL;
static const char *npre = "";

/* Writes one value's line: ni < 0 means no index, nj < 0 one index. */
static void dump(const char *n, long ni, long nj, long v)
{
  fprintf(dump_fp, "%s%s", npre, n);
  if (ni >= 0) fprintf(dump_fp, "[%ld]", ni);
  if (nj >= 0) fprintf(dump_fp, "[%ld]", nj);
  fprintf(dump_fp, " %ld\n", v);
}

/* A value on its own: one word. */
static void val(const char *n, long v)
{
  STEP(H, (unsigned long)v);
  if (dump_fp != NULL) dump(n, -1, -1, v);
}

static long f32_bits(float f)
{
  long u;
  memcpy(&u, &f, 4);
  return u;
}

/* A sprite's position in sim->sprite's list, from 1; 0 for none. */
static long place(SimSprite *p)
{
  SimSprite *sp;
  long n = 0;
  if (p == NULL) return 0;
  for (sp = sim->sprite; sp != NULL; sp = sp->next) {
    n++;
    if (sp == p) return n;
  }
  hl_fatal("state hash: a sprite pointer isn't in the sprite list");
  return 0;
}

static int big_endian(void)
{
  static const long one = 1;
  return *(const char *)&one == 0;
}

#define MAX_ROWS 120
static const unsigned char *rows[MAX_ROWS];

/* An array of nr rows, at rows[], of nc values of w bytes (1: u8, 2: s16,
   4: s32), packed into words. two says it has two indices. */
static void arr(const char *n, int two, int nr, int nc, int w)
{
  unsigned long h = H, word = 0;
  long total = (long)nr * nc, k = 0;
  int bits = 0, i, j;

  /* The manifest's shortcut: on a big-endian machine a word-aligned
     array's whole words are its memory. */
  if (dump_fp == NULL && big_endian() &&
      ((unsigned long)rows[0] & 3) == 0) {
    for (i = 1; i < nr && rows[i] == rows[i - 1] + nc * w; i++) ;
    if (i >= nr) {
      const unsigned long *p = (const unsigned long *)rows[0];
      long nw = total * w / 4;
      k = nw * 4 / w;
      while (nw-- > 0) {
        word = *p++;
        STEP(h, word);
      }
      word = 0;
    }
  }
  /* The rest, or all of it, from the values. */
  i = (int)(k / nc);
  j = (int)(k % nc);
  for (; i < nr; i++, j = 0) {
    for (; j < nc; j++) {
      long v;
      if (w == 1) {
        v = rows[i][j];
        word = (word << 8) | (unsigned long)v;
      } else if (w == 2) {
        v = ((const short *)rows[i])[j];
        word = (word << 16) | ((unsigned long)v & 0xffffUL);
      } else {
        v = ((const int *)rows[i])[j];
        word = (unsigned long)v;
      }
      bits += 8 * w;
      if (bits == 32) {
        STEP(h, word);
        word = 0;
        bits = 0;
      }
      if (dump_fp != NULL) dump(n, two ? i : j, two ? j : -1, v);
    }
  }
  if (bits != 0) {
    word <<= 32 - bits;
    STEP(h, word);
  }
  H = h;
}

/* What each manifest type means for a value x. */
#define GET_s16(x) ((long)(x))
#define GET_s32(x) ((long)(x))
#define GET_f32(x) f32_bits(x)
#define BYTES_u8 1
#define BYTES_s16 2
#define BYTES_s32 4
#define BYTES_f32 4
#define WIDTH(t, x) \
  { typedef char width_is_wrong[sizeof(x) == BYTES_##t ? 1 : -1]; \
    (void)sizeof(width_is_wrong); }

/* Arrays, by type. */
#define GET_u8(x) ((long)(unsigned char)(x))
#define ARR_u8(n, a) rows[0] = (const unsigned char *)(n); arr(#n, 0, 1, a, 1)
#define ARR_s16(n, a) rows[0] = (const unsigned char *)(n); arr(#n, 0, 1, a, 2)
#define ARR_s32(n, a) rows[0] = (const unsigned char *)(n); arr(#n, 0, 1, a, 4)
#define ARR_place(n, a) \
  for (i = 0; i < (a); i++) { \
    long v = place((n)[i]); \
    STEP(H, (unsigned long)v); \
    if (dump_fp != NULL) dump(#n, i, -1, v); \
  }
#define BYTES_place 4

static void hash_globals(void)
{
  int i;
#define ST_VAL(t, n) WIDTH(t, n) val(#n, GET_##t(n));
#define ST_ARR(t, n, a) WIDTH(t, (n)[0]) ARR_##t(n, a);
#define ST_ARR2(t, n, a, b) \
  WIDTH(t, (n)[0][0]) \
  { typedef char too_many_rows[(a) <= MAX_ROWS ? 1 : -1]; \
    (void)sizeof(too_many_rows); } \
  for (i = 0; i < (a); i++) rows[i] = (const unsigned char *)(n)[i]; \
  arr(#n, 1, a, b, BYTES_##t);
#include "statelist.h"
}

static void hash_sprite(SimSprite *sp)
{
#define ST_SPRITE(t, f) WIDTH(t, sp->f) val(#f, GET_##t(sp->f));
#include "statelist.h"
}

static void hash_view(SimView *v)
{
#define ST_VIEW(t, f) WIDTH(t, v->f) val(#f, GET_##t(v->f));
#include "statelist.h"
}

unsigned long hl_hash_state(void)
{
  SimSprite *sp;
  long n = 0;

  if (sim->editor == NULL || sim->editor->next != NULL ||
      sim->map == NULL || sim->map->next != NULL) {
    hl_fatal("state hash: needs one editor view and one map view");
  }

  H = 2166136261UL;
  hash_globals();

  for (sp = sim->sprite; sp != NULL; sp = sp->next) n++;
  val("sprites", n);
  n = 0;
  for (sp = sim->sprite; sp != NULL; sp = sp->next) {
    char pre[24];
    if (dump_fp != NULL) {
      sprintf(pre, "sprite[%ld].", n++);
      npre = pre;
    }
    hash_sprite(sp);
  }
  npre = "editor.";
  hash_view(sim->editor);
  npre = "map.";
  hash_view(sim->map);
  npre = "";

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
