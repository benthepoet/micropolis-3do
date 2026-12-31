/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Test scripts (docs/SCRIPT_FORMAT.md, version 1): parser, result-file
 * chain and SHA-256.
 *
 * Shared by every runner: the headless reference (refsim), and later the
 * ported core on the PC and the 3DO test-mode build. Strict C89, no OS
 * calls, no 3DO includes. The caller reads the file and passes its bytes.
 */
#ifndef MPS_H
#define MPS_H

#define MPS_VERSION 1

/* Start paths (header `start`). */
#define MPS_START_SCENARIO 1
#define MPS_START_CITY     2
#define MPS_START_GENERATE 3

/* Options, in header order (UISetOptions, micropolis.tcl:2729). */
#define MPS_OPT_AUTOBUDGET   0
#define MPS_OPT_AUTOGOTO     1
#define MPS_OPT_AUTOBULLDOZE 2
#define MPS_OPT_DISASTERS    3
#define MPS_OPT_SOUND        4
#define MPS_OPT_ANIMATION    5
#define MPS_OPT_MESSAGES     6
#define MPS_OPT_NOTICES      7
#define MPS_NOPTS            8

/* Event kinds. */
#define MPS_EV_TOOL      1   /* a = tool state 0-17 */
#define MPS_EV_PAN       2   /* a, b = world pixels */
#define MPS_EV_DOWN      3
#define MPS_EV_CDOWN     4
#define MPS_EV_DRAG      5
#define MPS_EV_UP        6
#define MPS_EV_TAX       7   /* a = 0-20 */
#define MPS_EV_FUND      8   /* a = MPS_FUND_*, b = 0-100 */
#define MPS_EV_PRIORITY  9   /* a = 0-4 */
#define MPS_EV_SPEED    10   /* a = 0-3 */
#define MPS_EV_PAUSE    11
#define MPS_EV_RESUME   12
#define MPS_EV_OPTION   13   /* a = MPS_OPT_*, b = 0 or 1 */
#define MPS_EV_DISASTER 14   /* a = MPS_DIS_* */

#define MPS_EV_BUDGET   15   /* a = MPS_BUD_* */
/* Another game. a = MPS_START_*; b = scenario 1-8, game level 1-3, or
   which of the script's cities[]. */
#define MPS_EV_START    16

/* Budget window sliders (event `fund`) and answers (event `budget`). */
#define MPS_FUND_ROAD      0
#define MPS_FUND_FIRE      1
#define MPS_FUND_POLICE    2

#define MPS_BUD_NONE       0   /* header: no standing answer */
#define MPS_BUD_OPEN       1   /* the menu's Budget entry */
#define MPS_BUD_CONTINUE   2
#define MPS_BUD_RESET      3
#define MPS_BUD_CANCEL     4

#define MPS_DIS_FIRE       0
#define MPS_DIS_FLOOD      1
#define MPS_DIS_MELTDOWN   2
#define MPS_DIS_AIRCRASH   3
#define MPS_DIS_TORNADO    4
#define MPS_DIS_EARTHQUAKE 5
#define MPS_DIS_MONSTER    6

#define MPS_NAME_MAX 24
#define MPS_CITY_MAX 64
#define MPS_CITIES 4         /* different cities that events may start */
#define MPS_ERR_MAX  120

typedef struct MpsEvent {
  long frame;
  int kind;
  long a, b;
  int line;                 /* source line, for messages */
} MpsEvent;

typedef struct MpsScript {
  char name[MPS_NAME_MAX + 1];
  int start;                /* MPS_START_* */
  int start_n;              /* scenario 1-8, or game level 1-3 */
  char city[MPS_CITY_MAX + 1];
  unsigned long seed;
  long frames;
  long every;
  int priority;
  int speed;
  int opt[MPS_NOPTS];
  int answer;               /* MPS_BUD_NONE, _CONTINUE or _CANCEL */
  int answer_line;          /* its source line */
  char cities[MPS_CITIES][MPS_CITY_MAX + 1];  /* for MPS_EV_START */
  int ncities;
  MpsEvent *ev;             /* nev events, frame order */
  long nev;
  char err[MPS_ERR_MAX + 1];  /* set when mps_parse fails */
} MpsScript;

/* Parses len bytes. Returns 0 on success. On failure returns -1, sets
   s->err to "line N: why", and frees anything it allocated. Allocates
   s->ev with malloc; free it with mps_free. */
int mps_parse(const char *text, long len, MpsScript *s);
void mps_free(MpsScript *s);

/* Names, for result files and messages. */
const char *mps_tool_name(int state);
const char *mps_opt_name(int opt);
const char *mps_disaster_name(int d);
const char *mps_fund_name(int f);
const char *mps_budget_name(int b);

/* FNV-1a, 32 bits: the hash the reference's state hash and call log use
   (ref/patches/headless/statehash.c, hl_hash_bytes). */
#define MPS_FNV_BASIS 2166136261UL
unsigned long mps_fnv(unsigned long h, const unsigned char *p,
                      unsigned long n);

/* The result file's chained checksum, updated after every frame:
   chain = FNV-1a over the 16 bytes chain, frame, state hash, call-log
   hash, each 32-bit big-endian, starting from MPS_FNV_BASIS. The first
   chain value going in is 0. */
unsigned long mps_chain(unsigned long chain, unsigned long frame,
                        unsigned long state, unsigned long calls);

/* SHA-256 of len bytes, as 64 lower-case hex digits and a NUL. */
void mps_sha256_hex(const unsigned char *p, unsigned long len,
                    char out[65]);

#endif
