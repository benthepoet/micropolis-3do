/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Test mode: the launcher (LaunchMe on the test disc).
 *
 * PORT_PLAN, Test tiers and "Crash display". It lists the scripts on the
 * disc (scripts/LIST), runs each one in a fresh runner task (tm_child.c),
 * and compares what the runner prints with the expected result file
 * (expected/<name>.res, the PC reference's). The screen shows, for each
 * script, its chained checksum and MATCH, the first mismatched frame, or
 * the failure: the script, the frame and the failing check. A runner
 * that dies without exiting (an abort, an undefined instruction) is a
 * crash, caught here because the launcher outlives it.
 *
 * Every result also goes to kprintf as a "tm:" line, and "tm: done" ends
 * a run of the whole list: tools/emu/scriptcheck.sh reads them.
 *
 * Test mode never writes: no NVRAM, no files.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "types.h"
#include "mem.h"
#include "io.h"
#include "msgport.h"
#include "kernel.h"
#include "task.h"
#include "filefunctions.h"
#include "filesystem.h"
#include "graphics.h"
#include "displayutils.h"
#include "controlpad.h"
#include "event.h"
#include "timerutils.h"
#include "debug.h"
#include "tm_msg.h"
#include <stdarg.h>

/* The devkit's C library has no sprintf, so a small one: %s %c %d %ld
   %lu, with the flags '-' and '0', a width and, for %s, a precision. */
static int tm_sprintf(char *out, const char *fmt, ...)
{
  va_list ap;
  char *o = out;
  va_start(ap, fmt);
  while (*fmt) {
    int left = 0, zero = 0, width = 0, prec = -1, lng = 0, len, i;
    char num[24];
    const char *str;
    if (*fmt != '%') { *o++ = *fmt++; continue; }
    fmt++;
    if (*fmt == '%') { *o++ = *fmt++; continue; }
    for (;; fmt++) {
      if (*fmt == '-') left = 1;
      else if (*fmt == '0') zero = 1;
      else break;
    }
    while (*fmt >= '0' && *fmt <= '9') width = width * 10 + (*fmt++ - '0');
    if (*fmt == '.') {
      prec = 0;
      fmt++;
      while (*fmt >= '0' && *fmt <= '9') prec = prec * 10 + (*fmt++ - '0');
    }
    if (*fmt == 'l') { lng = 1; fmt++; }
    if (*fmt == 's') {
      str = va_arg(ap, const char *);
      len = (int)strlen(str);
      if (prec >= 0 && len > prec) len = prec;
    } else if (*fmt == 'c') {
      num[0] = (char)va_arg(ap, int);
      num[1] = '\0';
      str = num; len = 1;
    } else {
      unsigned long u;
      int neg = 0;
      char *p = num + sizeof num - 1;
      if (*fmt == 'u') u = lng ? va_arg(ap, unsigned long) : va_arg(ap, unsigned int);
      else {
        long v = lng ? va_arg(ap, long) : (long)va_arg(ap, int);
        if (v < 0) { neg = 1; u = (unsigned long)(-(v + 1)) + 1UL; }
        else u = (unsigned long)v;
      }
      *p = '\0';
      do { *--p = (char)('0' + u % 10UL); u /= 10UL; } while (u != 0);
      if (neg) *--p = '-';
      str = p; len = (int)strlen(p);
    }
    fmt++;
    if (!left)
      for (i = len; i < width; i++) *o++ = zero ? '0' : ' ';
    for (i = 0; i < len; i++) *o++ = str[i];
    if (left)
      for (i = len; i < width; i++) *o++ = ' ';
  }
  *o = '\0';
  va_end(ap);
  return (int)(o - out);
}
#define sprintf tm_sprintf

#define SCREEN_W 320
#define SCREEN_H 240
#define MAX_SCRIPTS 32
#define MAX_EXPECT 1200          /* expected lines kept per script */

/* ---- screen (title-safe text, as spike/fz1speed) ---------------------- */

static ScreenContext sc;
static int scr_cur = 0;
static Item timer_io;

#define SAFE_X 16
#define SAFE_Y 16
#define ROW_H 9
#define SAFE_COLS 36
#define ROWS 23

#define WHITE  MakeRGB15(31, 31, 31)
#define GREY   MakeRGB15(18, 18, 18)
#define YELLOW MakeRGB15(31, 31, 0)
#define GREEN  MakeRGB15(0, 31, 0)
#define RED    MakeRGB15(31, 6, 6)

static unsigned long now_us(void)
{
  u32 s, us;
  GetUSecTime(timer_io, &s, &us);
  return (unsigned long)s * 1000000UL + (unsigned long)us;
}

/* Drawing time (docs/DRAWING.md, section 1): the worst screen of the
   last second, shown on the bottom row. */
static unsigned long draw_t0, draw_worst = 0, draw_shown = 0, draw_window = 0;

static void scr_begin(void)
{
  GrafCon gc;
  Rect r;
  draw_t0 = now_us();
  r.rect_XLeft = 0; r.rect_YTop = 0;
  r.rect_XRight = SCREEN_W; r.rect_YBottom = SCREEN_H;
  SetFGPen(&gc, MakeRGB15(0, 0, 0));
  FillRect(sc.sc_BitmapItems[scr_cur], &gc, &r);
}

static void scr_text(int row, const char *s, Color c)
{
  GrafCon gc;
  char clip[SAFE_COLS + 1];
  strncpy(clip, s, SAFE_COLS);
  clip[SAFE_COLS] = '\0';
  SetFGPen(&gc, c);
  SetBGPen(&gc, MakeRGB15(0, 0, 0));
  MoveTo(&gc, SAFE_X, SAFE_Y + row * ROW_H);
  DrawText8(&gc, sc.sc_BitmapItems[scr_cur], (const u8 *)clip);
}

static void scr_end(void)
{
  char buf[40];
  unsigned long t = now_us();
  unsigned long d = t - draw_t0;
  if (t - draw_window > 1000000UL) {
    draw_shown = draw_worst; draw_worst = 0; draw_window = t;
  }
  if (d > draw_worst) draw_worst = d;
  if (draw_worst > draw_shown) draw_shown = draw_worst;
  sprintf(buf, "Draw %lu.%03lu ms worst", draw_shown / 1000UL,
          draw_shown % 1000UL);
  scr_text(ROWS - 1, buf, GREY);
  DisplayScreen(sc.sc_Screens[scr_cur], 0);
  scr_cur = !scr_cur;
}

/* ---- disc files (read whole, read-only) ------------------------------- */

static char *read_file(const char *path, long *len)
{
  Item f, io;
  IOInfo info;
  FileStatus fs;
  char *data = NULL;
  long size, bs, blocks;

  f = OpenDiskFile((char *)path);
  if (f < 0) return NULL;
  io = CreateIOReq(NULL, 0, f, 0);
  if (io < 0) { CloseDiskFile(f); return NULL; }
  memset(&info, 0, sizeof info);
  memset(&fs, 0, sizeof fs);
  info.ioi_Command = CMD_STATUS;
  info.ioi_Recv.iob_Buffer = &fs;
  info.ioi_Recv.iob_Len = sizeof fs;
  if (DoIO(io, &info) >= 0) {
    size = (long)fs.fs_ByteCount;
    bs = (long)fs.fs.ds_DeviceBlockSize;
    blocks = (size + bs - 1) / bs;
    data = (char *)malloc((size_t)(blocks * bs + 1));
    if (data != NULL) {
      memset(&info, 0, sizeof info);
      info.ioi_Command = CMD_READ;
      info.ioi_Recv.iob_Buffer = data;
      info.ioi_Recv.iob_Len = (int32)(blocks * bs);
      if (blocks > 0 && DoIO(io, &info) < 0) { free(data); data = NULL; }
      else { data[size] = '\0'; *len = size; }
    }
  }
  DeleteIOReq(io);
  CloseDiskFile(f);
  return data;
}

/* Splits text into lines in place. Returns the count, and sets *more
   when text is left after `most` lines. */
static int split_lines(char *text, char **lines, int most, int *more)
{
  int n = 0;
  char *p = text;
  while (*p != '\0' && n < most) {
    lines[n++] = p;
    while (*p != '\0' && *p != '\n') p++;
    if (*p == '\n') *p++ = '\0';
  }
  *more = *p != '\0';
  return n;
}

/* ---- scripts ---------------------------------------------------------- */

#define ST_NOTRUN 0
#define ST_PASS   1
#define ST_DIFF   2
#define ST_FAIL   3              /* exited with an error: a failed check */
#define ST_CRASH  4              /* died without exiting */

typedef struct {
  char path[64];                 /* scripts/<group>/<name>.mps */
  char name[32];
  int status;
  char chain[12];                /* from the E line */
  long frame;                    /* last frame started */
  long diff_frame;               /* first mismatched F line's frame */
  char why[TM_TEXT + 1];         /* failing check, or last line */
  int tier3;                     /* in scripts/TIER3 */
} Script;

static Script scripts[MAX_SCRIPTS];
static int nscripts = 0;
static int list_too_long = 0;            /* scripts/LIST has more */
static int ntier3 = 0;

/* Marks the scripts that scripts/TIER3 names. */
static void load_tier3(void)
{
  long len;
  char *text = read_file("scripts/TIER3", &len);
  char *lines[MAX_SCRIPTS];
  int i, k, n, more;
  if (text == NULL) return;
  n = split_lines(text, lines, MAX_SCRIPTS, &more);
  for (i = 0; i < n; i++)
    for (k = 0; k < nscripts; k++)
      if (!strcmp(lines[i], scripts[k].path)) { scripts[k].tier3 = 1; ntier3++; }
  free(text);
}

static int load_list(void)
{
  long len;
  char *text = read_file("scripts/LIST", &len);
  char *lines[MAX_SCRIPTS];
  int i, n;
  if (text == NULL) return 0;
  n = split_lines(text, lines, MAX_SCRIPTS, &list_too_long);
  if (list_too_long)
    kprintf("tm: scripts/LIST has more than %d scripts; the rest are left out\n",
            MAX_SCRIPTS);
  for (i = 0; i < n; i++) {
    Script *s = &scripts[nscripts];
    const char *b;
    char *dot;
    if (lines[i][0] == '\0') continue;
    strncpy(s->path, lines[i], sizeof s->path - 1);
    b = strrchr(s->path, '/');
    strncpy(s->name, b ? b + 1 : s->path, sizeof s->name - 1);
    dot = strrchr(s->name, '.');
    if (dot) *dot = '\0';
    nscripts++;
  }
  return nscripts;
}

/* ---- one run ---------------------------------------------------------- */

static Item port;
static u32 port_sig;

/* The city as the runner last reported it, and the state hash of its last
   result line: M2's debug display. */
static long city_time, city_year, city_funds, city_pop;
static char state_sum[12];

/* Every script's times so far. */
static TmTime times[TM_PARTS];

static void show_running(Script *s, const char *plant)
{
  static const char *const months[12] = {
    "Jan", "Feb", "Mar", "Apr", "May", "Jun",
    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
  };
  char buf[64];
  scr_begin();
  scr_text(0, "Micropolis test mode", YELLOW);
  sprintf(buf, "Running %s", s->name);
  scr_text(2, buf, WHITE);
  if (strcmp(plant, "none")) {
    sprintf(buf, "Planted failure: %s", plant);
    scr_text(3, buf, YELLOW);
  }
  sprintf(buf, "Frame %ld", s->frame);
  scr_text(4, buf, WHITE);
  if (s->frame > 0) {
    sprintf(buf, "Date        %s %ld", months[(city_time % 48) >> 2],
            city_time / 48 + city_year);
    scr_text(6, buf, WHITE);
    sprintf(buf, "Funds       %ld", city_funds);
    scr_text(7, buf, WHITE);
    sprintf(buf, "Population  %ld", city_pop);
    scr_text(8, buf, WHITE);
    sprintf(buf, "Checksum    %s", state_sum);
    scr_text(9, buf, WHITE);
  }
  scr_end();
}

/* The frame an "F <frame> ..." line is for, or -1. */
static long f_frame(const char *l)
{
  if (l[0] != 'F' || l[1] != ' ') return -1;
  return strtol(l + 2, NULL, 10);
}

static void run_script(Script *s, const char *plant)
{
  char cmd[200], exp_path[80];
  char *exp_text, *exp_lines[MAX_EXPECT];
  int nexp = 0, got = 0, exited = 0, status = -1, seen_e = 0, more = 0;
  long len;
  Item child;

  s->status = ST_NOTRUN;
  s->chain[0] = '\0';
  s->frame = 0;
  s->diff_frame = -1;
  s->why[0] = '\0';
  state_sum[0] = '\0';

  sprintf(exp_path, "expected/%s.res", s->name);
  exp_text = read_file(exp_path, &len);
  if (exp_text == NULL) {
    s->status = ST_FAIL;
    sprintf(s->why, "no %s", exp_path);
    kprintf("tm: result %s FAILED frame 0: %s\n", s->name, s->why);
    return;
  }
  nexp = split_lines(exp_text, exp_lines, MAX_EXPECT, &more);
  if (more) {
    s->status = ST_FAIL;
    sprintf(s->why, "expected file over %d lines", MAX_EXPECT);
    kprintf("tm: result %s FAILED frame 0: %s\n", s->name, s->why);
    free(exp_text);
    return;
  }

  sprintf(cmd, "tmrun %ld %s -H ref/micropolis-activity -r %s",
          (long)port, plant, s->path);
  kprintf("tm: run %s plant %s\n", s->name, plant);
  show_running(s, plant);
  child = LoadProgram(cmd);
  if (child < 0) {
    s->status = ST_FAIL;
    strcpy(s->why, "could not start tmrun");
    if (exp_text) free(exp_text);
    return;
  }

  for (;;) {
    u32 sig = WaitSignal(port_sig | SIGF_DEADTASK);
    Item mi;
    while ((mi = GetMsg(port)) > 0) {
      Message *m = (Message *)LookupItem(mi);
      TmPacket *p = (TmPacket *)m->msg_DataPtr;
      if (p->kind == TM_FRAME) {
        s->frame = p->frame;
        city_time = p->city_time;
        city_year = p->year;
        city_funds = p->funds;
        city_pop = p->population;
        if ((p->frame & 63) == 0) show_running(s, plant);
      } else if (p->kind == TM_TIMES) {
        int k;
        for (k = 0; k < TM_PARTS; k++) {
          times[k].count += p->times[k].count;
          times[k].sum += p->times[k].sum;
          if (p->times[k].worst > times[k].worst)
            times[k].worst = p->times[k].worst;
        }
      } else if (p->kind == TM_LINE) {
        const char *l = p->text;
        if (!strncmp(l, "rt: exit ", 9)) {
          exited = 1;
          status = (int)strtol(l + 9, NULL, 10);
        } else if ((l[0] == '#' || l[0] == 'F' || l[0] == 'E') &&
                   l[1] == ' ') {
          /* A result line: the next expected one. The one that names
             the runner differs (docs/SCRIPT_FORMAT.md, section 5). */
          if (s->diff_frame < 0 &&
              !(got < nexp && !strncmp(l, "# runner ", 9) &&
                !strncmp(exp_lines[got], "# runner ", 9)) &&
              (got >= nexp || strcmp(l, exp_lines[got]) != 0)) {
            long fr = f_frame(l);
            if (fr < 0 && got < nexp) fr = f_frame(exp_lines[got]);
            s->diff_frame = fr < 0 ? s->frame : fr;
          }
          got++;
          if (l[0] == 'F') {
            /* "F <frame> <time> <funds> <state> <calls>": the fifth word. */
            const char *c = l;
            int k;
            for (k = 0; k < 4 && c != NULL; k++) {
              c = strchr(c, ' ');
              if (c != NULL) c++;
            }
            if (c != NULL) { strncpy(state_sum, c, 8); state_sum[8] = '\0'; }
          }
          if (l[0] == 'E') {
            /* "E <frames> <chain> <reason>": the third word. */
            const char *c = strchr(l + 2, ' ');
            int k = 0;
            seen_e = 1;
            if (c != NULL)
              for (c++; *c != '\0' && *c != ' ' && k < 11; c++)
                s->chain[k++] = *c;
            s->chain[k] = '\0';
          }
        } else if (s->why[0] == '\0' || strncmp(s->why, "rt:", 3)) {
          /* Keep the first runtime error, else the latest other line. */
          strncpy(s->why, l, TM_TEXT);
        }
      }
      ReplyMsg(mi, 0, NULL, 0);
    }
    if (sig & SIGF_DEADTASK) break;
  }
  if (exp_text) free(exp_text);

  if (!exited) {
    s->status = ST_CRASH;
    if (s->why[0] == '\0') strcpy(s->why, "runner died without exiting");
  } else if (status != 0 || !seen_e) {
    s->status = ST_FAIL;
  } else if (s->diff_frame >= 0 || got != nexp) {
    s->status = ST_DIFF;
    if (s->diff_frame < 0) s->diff_frame = s->frame;
  } else {
    s->status = ST_PASS;
  }

  switch (s->status) {
  case ST_PASS:
    kprintf("tm: result %s MATCH chain %s\n", s->name, s->chain);
    break;
  case ST_DIFF:
    kprintf("tm: result %s DIFFERENT first frame %ld chain %s\n",
            s->name, s->diff_frame, s->chain);
    break;
  case ST_FAIL:
    kprintf("tm: result %s FAILED frame %ld: %s\n", s->name, s->frame, s->why);
    break;
  default:
    kprintf("tm: result %s CRASH frame %ld: %s\n", s->name, s->frame, s->why);
    break;
  }
}

/* ---- results ---------------------------------------------------------- */

/* Rows a script's result takes on the results screen. */
static int result_rows(const Script *s)
{
  if (s->status == ST_PASS) return 1;
  if (s->status == ST_DIFF) return 2;
  if (s->status == ST_FAIL || s->status == ST_CRASH)
    return strlen(s->why) > SAFE_COLS ? 4 : 3;
  return 0;
}

/* Whether script i is one of those that ran. */
static int ran(int i)
{
  return scripts[i].status != ST_NOTRUN;
}

/* One page of results, from script `from`. Returns the first script of the
   next page, or -1 after the last. */
static int show_results(int from)
{
  char buf[64];
  int i, row = 2, bad = 0, count = 0, next = -1;
  scr_begin();
  scr_text(0, "Micropolis test mode: results", YELLOW);
  for (i = 0; i < nscripts; i++)
    if (ran(i)) { count++; if (scripts[i].status != ST_PASS) bad++; }
  sprintf(buf, "%d of %d match", count - bad, count);
  scr_text(1, buf, bad ? RED : GREEN);
  for (i = from; i < nscripts; i++) {
    Script *s = &scripts[i];
    if (!ran(i)) continue;
    /* Keep the last two rows: "more" and the drawing time. */
    if (row + result_rows(s) > ROWS - 2) {
      next = i;
      break;
    }
    switch (s->status) {
    case ST_PASS:
      sprintf(buf, "%-16.16s %-8s MATCH", s->name, s->chain);
      scr_text(row++, buf, GREEN);
      break;
    case ST_DIFF:
      sprintf(buf, "%-16.16s %s", s->name, s->chain);
      scr_text(row++, buf, WHITE);
      sprintf(buf, "  DIFFERENT from frame %ld", s->diff_frame);
      scr_text(row++, buf, RED);
      break;
    case ST_FAIL:
    case ST_CRASH:
      sprintf(buf, "%-16.16s %s", s->name,
              s->status == ST_CRASH ? "CRASH" : "FAILED CHECK");
      scr_text(row++, buf, RED);
      sprintf(buf, "  frame %ld", s->frame);
      scr_text(row++, buf, WHITE);
      scr_text(row++, s->why, RED);
      if (strlen(s->why) > SAFE_COLS) scr_text(row++, s->why + SAFE_COLS, RED);
      break;
    default:
      break;
    }
  }
  scr_text(ROWS - 2, "Up/Down: more pages, times last", GREY);
  scr_end();
  return next;
}

static const char *const parts[TM_PARTS] = {
  "0 valves, census", "1 map scan", "2 map scan", "3 map scan",
  "4 map scan", "5 map scan", "6 map scan", "7 map scan", "8 map scan",
  "9 census, tax", "10 decay, messages", "11 power", "12 pollution, land",
  "13 crime", "14 population", "15 fire, disaster", "Animated tiles"
};

static unsigned long average(const TmTime *t)
{
  return t->count ? t->sum / t->count : 0;
}

static void show_times(void)
{
  char buf[64];
  int i;
  scr_begin();
  scr_text(0, "Time per phase, ms", YELLOW);
  scr_text(1, "Phase               average   worst", GREY);
  for (i = 0; i < TM_PARTS; i++) {
    unsigned long a = average(&times[i]), w = times[i].worst;
    sprintf(buf, "%-18s %4lu.%02lu %4lu.%02lu", parts[i], a / 1000UL,
            a % 1000UL / 10UL, w / 1000UL, w % 1000UL / 10UL);
    scr_text(2 + i, buf, WHITE);
  }
  scr_text(ROWS - 2, "Up/Down: back to the results", GREY);
  scr_end();
}

/* The results' pages, then the times. Never returns. */
static void show_pages(void)
{
  Item vbl = GetVBLIOReq();
  int start[MAX_SCRIPTS + 1], n = 0, page = 0, from = 0;
  u32 prev = 0;
  /* Where each page starts: drawing one says where the next does. */
  while (from >= 0 && n < MAX_SCRIPTS) {
    start[n++] = from;
    from = show_results(from);
  }
  show_results(start[0]);
  kprintf("tm: done\n");
  for (;;) {
    u32 b = 0, press;
    WaitVBL(vbl, 1);
    DoControlPad(1, &b, 0);
    press = b & ~prev;
    prev = b;
    if (press & ControlDown) page = (page + 1) % (n + 1);
    else if (press & ControlUp) page = (page + n) % (n + 1);
    else continue;
    if (page == n) show_times();
    else show_results(start[page]);
  }
}

/* ---- menu ------------------------------------------------------------- */

/* Entries: run all, each script, the launcher's own tests, then the
   FZ-1's set, last so that Up reaches it from the top. The
   wrong-result plant changes smoke-city's "F 50" line: its every is 50. */
#define PLANT_UNDEF "undef:40"
#define PLANT_CHECK "check:40"
#define PLANT_DIFF  "diff:50"
#define NTESTS 3

static int menu(void)
{
  Item vbl = GetVBLIOReq();
  int sel = 0, n = nscripts + 1 + NTESTS + (ntier3 > 0), redraw = 1;
  u32 prev = 0;
  for (;;) {
    u32 b = 0, press;
    if (redraw) {
      char buf[64];
      int i, row = 3, first = sel - 8;
      if (first > n - 17) first = n - 17;
      if (first < 0) first = 0;
      scr_begin();
      scr_text(0, "Micropolis test mode", YELLOW);
      scr_text(1, "Up/Down: choose  A/B/C: run", GREY);
      if (list_too_long) {
        sprintf(buf, "LIST over %d scripts: rest left out", MAX_SCRIPTS);
        scr_text(20, buf, RED);
      }
      for (i = first; i < n && row < 20; i++, row++) {
        if (i == 0) sprintf(buf, "Run all %d scripts", nscripts);
        else if (i <= nscripts) sprintf(buf, "%s", scripts[i - 1].path + 8);
        else if (i == nscripts + 1) sprintf(buf, "Crash test: bad instruction");
        else if (i == nscripts + 2) sprintf(buf, "Crash test: failed check");
        else if (i == nscripts + 3) sprintf(buf, "Test: wrong result line");
        else sprintf(buf, "Run the FZ-1 set, %d scripts", ntier3);
        {
          char line[64];
          /* The font has no '>'. */
          sprintf(line, "%s %s", i == sel ? "--" : "  ", buf);
          scr_text(row, line, i == sel ? WHITE : GREY);
        }
      }
      scr_end();
      redraw = 0;
    }
    WaitVBL(vbl, 1);
    DoControlPad(1, &b, 0);
    press = b & ~prev;            /* act on new presses only */
    prev = b;
    if (press & (ControlA | ControlB | ControlC | ControlStart)) return sel;
    if (press & ControlDown) { sel = (sel + 1) % n; redraw = 1; }
    if (press & ControlUp) { sel = (sel + n - 1) % n; redraw = 1; }
  }
}

int main(int argc, char **argv)
{
  int sel, i;
  (void)argc; (void)argv;

  if (CreateBasicDisplay(&sc, DI_TYPE_DEFAULT, 2) < 0) return 1;
  InitControlPad(1);
  timer_io = GetTimerIOReq();
  port = CreateMsgPort(TM_PORT_NAME, 0, 0);
  if (port < 0) { kprintf("tm: no message port\n"); return 1; }
  port_sig = ((MsgPort *)LookupItem(port))->mp_Signal;
  kprintf("tm: %d scripts\n", load_list());
  load_tier3();

  sel = menu();
  if (sel == 0) {
    for (i = 0; i < nscripts; i++) run_script(&scripts[i], "none");
  } else if (sel <= nscripts) {
    run_script(&scripts[sel - 1], "none");
  } else if (sel == nscripts + 1 + NTESTS) {
    for (i = 0; i < nscripts; i++)
      if (scripts[i].tier3) run_script(&scripts[i], "none");
  } else {
    /* The launcher's own tests run the first script with a planted
       failure. */
    Script *s = &scripts[0];
    run_script(s, sel == nscripts + 1 ? PLANT_UNDEF :
               sel == nscripts + 2 ? PLANT_CHECK : PLANT_DIFF);
  }
  for (i = 0; i < TM_PARTS; i++)
    /* kprintf prints at most three values properly. */
    kprintf("tm: time %s: average %d us, worst %d us\n", parts[i],
            (int)average(&times[i]), (int)times[i].worst);
  show_pages();
  return 0;
}
