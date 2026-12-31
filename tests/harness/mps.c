/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Test scripts: parser, chain and SHA-256. See mps.h and
 * docs/SCRIPT_FORMAT.md. Strict C89.
 */
#include <stdlib.h>
#include <string.h>
#include "mps.h"

/* ---- names ------------------------------------------------------------ */

/* Tool states 0-17 (src/sim/headers/sim.h:429-446). */
static const char *tool_names[] = {
  "res", "com", "ind", "fire", "query", "police", "wire", "dozer",
  "rail", "road", "chalk", "eraser", "stadium", "park", "seaport",
  "coal", "nuclear", "airport"
};
#define NTOOLS 18

static const char *opt_names[MPS_NOPTS] = {
  "autobudget", "autogoto", "autobulldoze", "disasters", "sound",
  "animation", "messages", "notices"
};

static const char *dis_names[] = {
  "fire", "flood", "meltdown", "aircrash", "tornado", "earthquake",
  "monster"
};
#define NDIS 7

static const char *fund_names[] = { "road", "fire", "police" };
#define NFUND 3

/* MPS_BUD_*; 0 is no name a script can write. */
static const char *bud_names[] = {
  "?", "open", "continue", "reset", "cancel"
};
#define NBUD 5

const char *mps_tool_name(int state)
{
  return (state >= 0 && state < NTOOLS) ? tool_names[state] : "?";
}

const char *mps_opt_name(int opt)
{
  return (opt >= 0 && opt < MPS_NOPTS) ? opt_names[opt] : "?";
}

const char *mps_disaster_name(int d)
{
  return (d >= 0 && d < NDIS) ? dis_names[d] : "?";
}

const char *mps_fund_name(int f)
{
  return (f >= 0 && f < NFUND) ? fund_names[f] : "?";
}

const char *mps_budget_name(int b)
{
  return (b > 0 && b < NBUD) ? bud_names[b] : "?";
}

static int lookup(const char *w, const char **names, int n)
{
  int i;
  for (i = 0; i < n; i++) {
    if (strcmp(w, names[i]) == 0) return i;
  }
  return -1;
}

/* ---- hashes ----------------------------------------------------------- */

unsigned long mps_fnv(unsigned long h, const unsigned char *p,
                      unsigned long n)
{
  while (n--) {
    h ^= *p++;
    h = (h * 16777619UL) & 0xffffffffUL;
  }
  return h;
}

static void put32(unsigned char *b, unsigned long v)
{
  b[0] = (unsigned char)((v >> 24) & 0xff);
  b[1] = (unsigned char)((v >> 16) & 0xff);
  b[2] = (unsigned char)((v >> 8) & 0xff);
  b[3] = (unsigned char)(v & 0xff);
}

unsigned long mps_chain(unsigned long chain, unsigned long frame,
                        unsigned long state, unsigned long calls)
{
  unsigned char b[16];
  put32(b, chain);
  put32(b + 4, frame);
  put32(b + 8, state);
  put32(b + 12, calls);
  return mps_fnv(MPS_FNV_BASIS, b, 16);
}

/* SHA-256 (FIPS 180-4). unsigned long is at least 32 bits; every value
   is masked to 32. */
#define M32(x) ((x) & 0xffffffffUL)
#define ROR(x, n) M32(((x) >> (n)) | ((x) << (32 - (n))))

static const unsigned long sha_k[64] = {
  0x428a2f98UL, 0x71374491UL, 0xb5c0fbcfUL, 0xe9b5dba5UL, 0x3956c25bUL,
  0x59f111f1UL, 0x923f82a4UL, 0xab1c5ed5UL, 0xd807aa98UL, 0x12835b01UL,
  0x243185beUL, 0x550c7dc3UL, 0x72be5d74UL, 0x80deb1feUL, 0x9bdc06a7UL,
  0xc19bf174UL, 0xe49b69c1UL, 0xefbe4786UL, 0x0fc19dc6UL, 0x240ca1ccUL,
  0x2de92c6fUL, 0x4a7484aaUL, 0x5cb0a9dcUL, 0x76f988daUL, 0x983e5152UL,
  0xa831c66dUL, 0xb00327c8UL, 0xbf597fc7UL, 0xc6e00bf3UL, 0xd5a79147UL,
  0x06ca6351UL, 0x14292967UL, 0x27b70a85UL, 0x2e1b2138UL, 0x4d2c6dfcUL,
  0x53380d13UL, 0x650a7354UL, 0x766a0abbUL, 0x81c2c92eUL, 0x92722c85UL,
  0xa2bfe8a1UL, 0xa81a664bUL, 0xc24b8b70UL, 0xc76c51a3UL, 0xd192e819UL,
  0xd6990624UL, 0xf40e3585UL, 0x106aa070UL, 0x19a4c116UL, 0x1e376c08UL,
  0x2748774cUL, 0x34b0bcb5UL, 0x391c0cb3UL, 0x4ed8aa4aUL, 0x5b9cca4fUL,
  0x682e6ff3UL, 0x748f82eeUL, 0x78a5636fUL, 0x84c87814UL, 0x8cc70208UL,
  0x90befffaUL, 0xa4506cebUL, 0xbef9a3f7UL, 0xc67178f2UL
};

static void sha_block(unsigned long *h, const unsigned char *p)
{
  unsigned long w[64], a, b, c, d, e, f, g, hh, t1, t2;
  int i;

  for (i = 0; i < 16; i++) {
    w[i] = ((unsigned long)p[4 * i] << 24) |
           ((unsigned long)p[4 * i + 1] << 16) |
           ((unsigned long)p[4 * i + 2] << 8) |
           (unsigned long)p[4 * i + 3];
  }
  for (i = 16; i < 64; i++) {
    unsigned long s0 = ROR(w[i - 15], 7) ^ ROR(w[i - 15], 18) ^
                       (w[i - 15] >> 3);
    unsigned long s1 = ROR(w[i - 2], 17) ^ ROR(w[i - 2], 19) ^
                       (w[i - 2] >> 10);
    w[i] = M32(w[i - 16] + s0 + w[i - 7] + s1);
  }
  a = h[0]; b = h[1]; c = h[2]; d = h[3];
  e = h[4]; f = h[5]; g = h[6]; hh = h[7];
  for (i = 0; i < 64; i++) {
    t1 = M32(hh + (ROR(e, 6) ^ ROR(e, 11) ^ ROR(e, 25)) +
             ((e & f) ^ (M32(~e) & g)) + sha_k[i] + w[i]);
    t2 = M32((ROR(a, 2) ^ ROR(a, 13) ^ ROR(a, 22)) +
             ((a & b) ^ (a & c) ^ (b & c)));
    hh = g; g = f; f = e; e = M32(d + t1);
    d = c; c = b; b = a; a = M32(t1 + t2);
  }
  h[0] = M32(h[0] + a); h[1] = M32(h[1] + b);
  h[2] = M32(h[2] + c); h[3] = M32(h[3] + d);
  h[4] = M32(h[4] + e); h[5] = M32(h[5] + f);
  h[6] = M32(h[6] + g); h[7] = M32(h[7] + hh);
}

void mps_sha256_hex(const unsigned char *p, unsigned long len, char out[65])
{
  static const char hex[] = "0123456789abcdef";
  unsigned long h[8];
  unsigned char tail[128];
  unsigned long n = len, rest, bits_hi, bits_lo;
  int i, tn;

  h[0] = 0x6a09e667UL; h[1] = 0xbb67ae85UL; h[2] = 0x3c6ef372UL;
  h[3] = 0xa54ff53aUL; h[4] = 0x510e527fUL; h[5] = 0x9b05688cUL;
  h[6] = 0x1f83d9abUL; h[7] = 0x5be0cd19UL;

  while (n >= 64) {
    sha_block(h, p);
    p += 64;
    n -= 64;
  }
  rest = n;
  memset(tail, 0, sizeof tail);
  memcpy(tail, p, (size_t)rest);
  tail[rest] = 0x80;
  tn = (rest < 56) ? 64 : 128;
  /* Length in bits, 64-bit big-endian, from a 32-bit-safe split. */
  bits_hi = (len >> 29) & 0x7UL;
  bits_lo = M32(len << 3);
  put32(tail + tn - 8, bits_hi);
  put32(tail + tn - 4, bits_lo);
  sha_block(h, tail);
  if (tn == 128) sha_block(h, tail + 64);

  for (i = 0; i < 32; i++) {
    unsigned int byte = (unsigned int)((h[i / 4] >> (24 - 8 * (i % 4))) & 0xff);
    out[2 * i] = hex[byte >> 4];
    out[2 * i + 1] = hex[byte & 15];
  }
  out[64] = '\0';
}

/* ---- parser ----------------------------------------------------------- */

#define LINE_MAX_ 120
#define MAX_WORDS 6

typedef struct Parser {
  MpsScript *s;
  int line;
  long cap;
  int seen_version, seen_name, seen_start, seen_seed, seen_frames;
  int seen_every, seen_priority, seen_speed, seen_answer;
  int seen_opt[MPS_NOPTS];
  int in_events;
} Parser;

static void set_err(Parser *ps, const char *why, const char *word)
{
  char *e = ps->s->err;
  char num[16];
  int n = ps->line, i = 0, j;
  char rev[16];

  /* "line N: why[ 'word']" without sprintf, to stay free of stdio. */
  strcpy(e, "line ");
  do {
    rev[i++] = (char)('0' + n % 10);
    n /= 10;
  } while (n > 0 && i < 15);
  for (j = 0; j < i; j++) num[j] = rev[i - 1 - j];
  num[i] = '\0';
  strcat(e, num);
  strcat(e, ": ");
  strncat(e, why, MPS_ERR_MAX - strlen(e));
  if (word != NULL && strlen(e) + strlen(word) + 3 <= MPS_ERR_MAX) {
    strcat(e, " '");
    strcat(e, word);
    strcat(e, "'");
  }
}

/* Decimal with optional '-', at most 10 digits, in [lo, hi]. */
static int get_num(Parser *ps, const char *w, long lo, long hi, long *out)
{
  const char *p = w;
  int neg = 0, digits = 0;
  unsigned long v = 0;

  if (*p == '-') { neg = 1; p++; }
  for (; *p; p++) {
    unsigned long d;
    if (*p < '0' || *p > '9' || ++digits > 10) {
      set_err(ps, "not a number", w);
      return -1;
    }
    /* Test before multiplying: unsigned long may be 32 bits (the 3DO,
       gcc -m32), and v * 10 would wrap first. */
    d = (unsigned long)(*p - '0');
    if (v > (2147483647UL - d) / 10UL) {
      set_err(ps, "number out of range", w);
      return -1;
    }
    v = v * 10UL + d;
  }
  if (digits == 0) {
    set_err(ps, "not a number", w);
    return -1;
  }
  *out = neg ? -(long)v : (long)v;
  if (*out < lo || *out > hi) {
    set_err(ps, "number out of range", w);
    return -1;
  }
  return 0;
}

/* 0 to 4294967295. */
static int get_seed(Parser *ps, const char *w, unsigned long *out)
{
  const char *p = w;
  unsigned long v = 0, d;
  int digits = 0;

  for (; *p; p++) {
    if (*p < '0' || *p > '9' || ++digits > 10) {
      set_err(ps, "not a seed", w);
      return -1;
    }
    d = (unsigned long)(*p - '0');
    if (v > (4294967295UL - d) / 10UL) {
      set_err(ps, "seed out of range", w);
      return -1;
    }
    v = v * 10UL + d;
  }
  if (digits == 0) {
    set_err(ps, "not a seed", w);
    return -1;
  }
  *out = v;
  return 0;
}

static int nargs(Parser *ps, int nw, int want, const char *what)
{
  if (nw != want) {
    set_err(ps, "wrong number of words for", what);
    return -1;
  }
  return 0;
}

static int once(Parser *ps, int *seen, const char *what)
{
  if (*seen) {
    set_err(ps, "repeated header line", what);
    return -1;
  }
  *seen = 1;
  return 0;
}

/* What to start: the words after `start`, in the header and in an event.
   city has room for MPS_CITY_MAX and a NUL. */
static int start_words(Parser *ps, char **w, int nw, int *start, int *n,
                       char *city)
{
  const char *p;
  long v;

  if (nargs(ps, nw, 2, "start")) return -1;
  if (strcmp(w[0], "scenario") == 0) {
    if (get_num(ps, w[1], 1, 8, &v)) return -1;
    *start = MPS_START_SCENARIO;
    *n = (int)v;
  } else if (strcmp(w[0], "generate") == 0) {
    if (get_num(ps, w[1], 1, 3, &v)) return -1;
    *start = MPS_START_GENERATE;
    *n = (int)v;
  } else if (strcmp(w[0], "city") == 0) {
    if (strlen(w[1]) > MPS_CITY_MAX) {
      set_err(ps, "city file name too long", w[1]);
      return -1;
    }
    for (p = w[1]; *p; p++) {
      if (*p == '/' || *p == '\\') {
        set_err(ps, "city is a file name in cities/, not a path", w[1]);
        return -1;
      }
    }
    *start = MPS_START_CITY;
    strcpy(city, w[1]);
  } else {
    set_err(ps, "start must be scenario, city or generate", w[0]);
    return -1;
  }
  return 0;
}

static int header_line(Parser *ps, char **w, int nw)
{
  MpsScript *s = ps->s;
  long v;
  int i;

  if (!ps->seen_version) {
    if (nw != 2 || strcmp(w[0], "micropolis-script") != 0) {
      set_err(ps, "first line must be 'micropolis-script 1'", NULL);
      return -1;
    }
    if (get_num(ps, w[1], MPS_VERSION, MPS_VERSION, &v)) return -1;
    ps->seen_version = 1;
    return 0;
  }
  if (strcmp(w[0], "name") == 0) {
    const char *p;
    if (nargs(ps, nw, 2, "name") || once(ps, &ps->seen_name, "name"))
      return -1;
    if (strlen(w[1]) > MPS_NAME_MAX) {
      set_err(ps, "name longer than 24 characters", w[1]);
      return -1;
    }
    for (p = w[1]; *p; p++) {
      if (!((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') ||
            *p == '-')) {
        set_err(ps, "name may use only a-z, 0-9 and -", w[1]);
        return -1;
      }
    }
    strcpy(s->name, w[1]);
    return 0;
  }
  if (strcmp(w[0], "start") == 0) {
    if (once(ps, &ps->seen_start, "start")) return -1;
    return start_words(ps, w + 1, nw - 1, &s->start, &s->start_n, s->city);
  }
  if (strcmp(w[0], "seed") == 0) {
    if (nargs(ps, nw, 2, "seed") || once(ps, &ps->seen_seed, "seed"))
      return -1;
    return get_seed(ps, w[1], &s->seed);
  }
  if (strcmp(w[0], "frames") == 0) {
    if (nargs(ps, nw, 2, "frames") || once(ps, &ps->seen_frames, "frames"))
      return -1;
    if (get_num(ps, w[1], 1, 2147483647L, &v)) return -1;
    s->frames = v;
    return 0;
  }
  if (strcmp(w[0], "every") == 0) {
    if (nargs(ps, nw, 2, "every") || once(ps, &ps->seen_every, "every"))
      return -1;
    if (get_num(ps, w[1], 1, 2147483647L, &v)) return -1;
    s->every = v;
    return 0;
  }
  if (strcmp(w[0], "priority") == 0) {
    if (nargs(ps, nw, 2, "priority") ||
        once(ps, &ps->seen_priority, "priority")) return -1;
    if (get_num(ps, w[1], 0, 4, &v)) return -1;
    s->priority = (int)v;
    return 0;
  }
  if (strcmp(w[0], "speed") == 0) {
    if (nargs(ps, nw, 2, "speed") || once(ps, &ps->seen_speed, "speed"))
      return -1;
    if (get_num(ps, w[1], 0, 3, &v)) return -1;
    s->speed = (int)v;
    return 0;
  }
  if (strcmp(w[0], "option") == 0) {
    if (nargs(ps, nw, 3, "option")) return -1;
    i = lookup(w[1], opt_names, MPS_NOPTS);
    if (i < 0) {
      set_err(ps, "unknown option", w[1]);
      return -1;
    }
    if (once(ps, &ps->seen_opt[i], w[1])) return -1;
    if (get_num(ps, w[2], 0, 1, &v)) return -1;
    s->opt[i] = (int)v;
    return 0;
  }
  if (strcmp(w[0], "answer") == 0) {
    if (nargs(ps, nw, 3, "answer") ||
        once(ps, &ps->seen_answer, "answer")) return -1;
    if (strcmp(w[1], "budget") != 0) {
      set_err(ps, "answer must be for budget", w[1]);
      return -1;
    }
    i = lookup(w[2], bud_names, NBUD);
    if (i != MPS_BUD_CONTINUE && i != MPS_BUD_CANCEL) {
      set_err(ps, "standing answer must be continue or cancel", w[2]);
      return -1;
    }
    s->answer = i;
    s->answer_line = ps->line;
    return 0;
  }
  set_err(ps, "unknown header line", w[0]);
  return -1;
}

static int header_done(Parser *ps)
{
  int i;
  if (!ps->seen_version) {
    set_err(ps, "empty script", NULL);
    return -1;
  }
  if (!ps->seen_name) { set_err(ps, "missing header line", "name"); return -1; }
  if (!ps->seen_start) { set_err(ps, "missing header line", "start"); return -1; }
  if (!ps->seen_seed) { set_err(ps, "missing header line", "seed"); return -1; }
  if (!ps->seen_frames) { set_err(ps, "missing header line", "frames"); return -1; }
  if (!ps->seen_priority) {
    set_err(ps, "missing header line", "priority");
    return -1;
  }
  if (!ps->seen_speed) { set_err(ps, "missing header line", "speed"); return -1; }
  for (i = 0; i < MPS_NOPTS; i++) {
    if (!ps->seen_opt[i]) {
      set_err(ps, "missing option", opt_names[i]);
      return -1;
    }
  }
  return 0;
}

static int add_event(Parser *ps, long frame, int kind, long a, long b)
{
  MpsScript *s = ps->s;
  MpsEvent *e;

  if (s->nev == ps->cap) {
    long ncap = ps->cap ? ps->cap * 2 : 64;
    MpsEvent *n = (MpsEvent *)malloc((size_t)ncap * sizeof(MpsEvent));
    if (n == NULL) {
      set_err(ps, "out of memory", NULL);
      return -1;
    }
    if (s->nev) memcpy(n, s->ev, (size_t)s->nev * sizeof(MpsEvent));
    free(s->ev);
    s->ev = n;
    ps->cap = ncap;
  }
  e = &s->ev[s->nev++];
  e->frame = frame;
  e->kind = kind;
  e->a = a;
  e->b = b;
  e->line = ps->line;
  return 0;
}

/* World pixels: 120 x 100 tiles of 16 (WORLD_X, WORLD_Y in sim.h). */
static int get_xy(Parser *ps, char **w, long *x, long *y)
{
  if (get_num(ps, w[0], 0, 120L * 16 - 1, x)) return -1;
  return get_num(ps, w[1], 0, 100L * 16 - 1, y);
}

static int event_line(Parser *ps, char **w, int nw)
{
  MpsScript *s = ps->s;
  long frame, a = 0, b = 0;
  int i;
  const char *ev;

  if (get_num(ps, w[0] + 1, 0, 2147483647L, &frame)) return -1;
  if (s->nev > 0 && frame < s->ev[s->nev - 1].frame) {
    set_err(ps, "frame numbers must not go down", w[0]);
    return -1;
  }
  if (frame >= s->frames) {
    set_err(ps, "event at or after the last frame never runs", w[0]);
    return -1;
  }
  if (nw < 2) {
    set_err(ps, "missing event after", w[0]);
    return -1;
  }
  ev = w[1];
  w += 2;
  nw -= 2;

  if (strcmp(ev, "tool") == 0) {
    if (nargs(ps, nw, 1, ev)) return -1;
    i = lookup(w[0], tool_names, NTOOLS);
    if (i < 0) {
      set_err(ps, "unknown tool", w[0]);
      return -1;
    }
    return add_event(ps, frame, MPS_EV_TOOL, i, 0);
  }
  if (strcmp(ev, "pan") == 0 || strcmp(ev, "down") == 0 ||
      strcmp(ev, "cdown") == 0 || strcmp(ev, "drag") == 0 ||
      strcmp(ev, "up") == 0) {
    int kind = ev[0] == 'p' ? MPS_EV_PAN :
               ev[0] == 'd' && ev[1] == 'o' ? MPS_EV_DOWN :
               ev[0] == 'c' ? MPS_EV_CDOWN :
               ev[0] == 'd' ? MPS_EV_DRAG : MPS_EV_UP;
    if (nargs(ps, nw, 2, ev) || get_xy(ps, w, &a, &b)) return -1;
    return add_event(ps, frame, kind, a, b);
  }
  if (strcmp(ev, "tax") == 0) {
    if (nargs(ps, nw, 1, ev) || get_num(ps, w[0], 0, 20, &a)) return -1;
    return add_event(ps, frame, MPS_EV_TAX, a, 0);
  }
  if (strcmp(ev, "priority") == 0) {
    if (nargs(ps, nw, 1, ev) || get_num(ps, w[0], 0, 4, &a)) return -1;
    return add_event(ps, frame, MPS_EV_PRIORITY, a, 0);
  }
  if (strcmp(ev, "speed") == 0) {
    if (nargs(ps, nw, 1, ev) || get_num(ps, w[0], 0, 3, &a)) return -1;
    return add_event(ps, frame, MPS_EV_SPEED, a, 0);
  }
  if (strcmp(ev, "pause") == 0 || strcmp(ev, "resume") == 0) {
    if (nargs(ps, nw, 0, ev)) return -1;
    return add_event(ps, frame,
                     ev[0] == 'p' ? MPS_EV_PAUSE : MPS_EV_RESUME, 0, 0);
  }
  if (strcmp(ev, "option") == 0) {
    if (nargs(ps, nw, 2, ev)) return -1;
    i = lookup(w[0], opt_names, MPS_NOPTS);
    if (i < 0) {
      set_err(ps, "unknown option", w[0]);
      return -1;
    }
    if (get_num(ps, w[1], 0, 1, &b)) return -1;
    return add_event(ps, frame, MPS_EV_OPTION, i, b);
  }
  if (strcmp(ev, "disaster") == 0) {
    if (nargs(ps, nw, 1, ev)) return -1;
    i = lookup(w[0], dis_names, NDIS);
    if (i < 0) {
      set_err(ps, "unknown disaster", w[0]);
      return -1;
    }
    if (i == MPS_DIS_AIRCRASH) {
      /* Upstream builds with -DNO_AIRCRASH, so `sim HasAirCrash` is 0
         and the menu has no entry (whead.tcl:281). */
      set_err(ps, "no air crash in this game (NO_AIRCRASH)", NULL);
      return -1;
    }
    return add_event(ps, frame, MPS_EV_DISASTER, i, 0);
  }
  /* Whether the budget is open is the runner's to check (STUB_SPEC,
     section 12). */
  if (strcmp(ev, "fund") == 0) {
    if (nargs(ps, nw, 2, ev)) return -1;
    i = lookup(w[0], fund_names, NFUND);
    if (i < 0) {
      set_err(ps, "unknown fund", w[0]);
      return -1;
    }
    if (get_num(ps, w[1], 0, 100, &b)) return -1;
    return add_event(ps, frame, MPS_EV_FUND, i, b);
  }
  if (strcmp(ev, "budget") == 0) {
    if (nargs(ps, nw, 1, ev)) return -1;
    i = lookup(w[0], bud_names, NBUD);
    if (i <= MPS_BUD_NONE) {
      set_err(ps, "budget must be open, continue, reset or cancel", w[0]);
      return -1;
    }
    return add_event(ps, frame, MPS_EV_BUDGET, i, 0);
  }
  if (strcmp(ev, "start") == 0) {
    char city[MPS_CITY_MAX + 1];
    int start, n = 0;
    if (start_words(ps, w, nw, &start, &n, city)) return -1;
    if (start == MPS_START_CITY) {
      for (n = 0; n < s->ncities; n++) {
        if (strcmp(s->cities[n], city) == 0) break;
      }
      if (n == MPS_CITIES) {
        set_err(ps, "more than 4 different cities to start", city);
        return -1;
      }
      if (n == s->ncities) strcpy(s->cities[s->ncities++], city);
    }
    return add_event(ps, frame, MPS_EV_START, start, n);
  }
  /* Saves come in M8. */
  if (strcmp(ev, "save") == 0 || strcmp(ev, "load") == 0) {
    set_err(ps, "reserved event, not supported yet", ev);
    return -1;
  }
  set_err(ps, "unknown event", ev);
  return -1;
}

int mps_parse(const char *text, long len, MpsScript *s)
{
  Parser ps;
  char buf[LINE_MAX_ + 2];
  char *w[MAX_WORDS + 1];
  long pos = 0;
  int i;

  memset(s, 0, sizeof *s);
  memset(&ps, 0, sizeof ps);
  ps.s = s;
  s->every = 1;

  while (pos < len) {
    long start = pos, n;
    int nw = 0;
    char *p;

    ps.line++;
    while (pos < len && text[pos] != '\n') pos++;
    n = pos - start;
    if (pos == len) {
      set_err(&ps, "last line has no line end", NULL);
      goto fail;
    }
    pos++;                                  /* the LF */
    if (n > LINE_MAX_) {
      set_err(&ps, "line longer than 120 characters", NULL);
      goto fail;
    }
    memcpy(buf, text + start, (size_t)n);
    buf[n] = '\0';
    for (i = 0; i < n; i++) {
      unsigned char c = (unsigned char)buf[i];
      if (c == '#') { buf[i] = '\0'; break; }
      if (c < 32 || c > 126) {
        set_err(&ps, "character outside printable ASCII (tab or CR?)",
                NULL);
        goto fail;
      }
    }
    for (p = buf; *p; ) {
      while (*p == ' ') *p++ = '\0';
      if (*p == '\0') break;
      if (nw == MAX_WORDS) {
        set_err(&ps, "too many words", NULL);
        goto fail;
      }
      w[nw++] = p;
      while (*p && *p != ' ') p++;
    }
    if (nw == 0) continue;

    if (w[0][0] == '@') {
      if (!ps.in_events) {
        if (header_done(&ps)) goto fail;
        ps.in_events = 1;
      }
      if (event_line(&ps, w, nw)) goto fail;
    } else {
      if (ps.in_events) {
        set_err(&ps, "header line after the first event", w[0]);
        goto fail;
      }
      if (header_line(&ps, w, nw)) goto fail;
    }
  }
  if (!ps.in_events && header_done(&ps)) goto fail;
  return 0;

fail:
  free(s->ev);
  s->ev = NULL;
  s->nev = 0;
  return -1;
}

void mps_free(MpsScript *s)
{
  free(s->ev);
  s->ev = NULL;
  s->nev = 0;
}
