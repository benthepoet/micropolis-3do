/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * M0a FZ-1 speed test: the Portfolio side.
 *
 * The program is the headless reference (refsim) from spike/armrefsim,
 * built the same way, with this file in place of rt_arm.s. It provides:
 *
 *  - the runtime's eight I/O primitives (rt.h) on Portfolio. Files are
 *    read whole from the disc when opened; nothing is ever written.
 *    Console text goes to kprintf and is kept for the results screen;
 *  - main(): a menu of runs, then the driver's main (renamed hl_main)
 *    with that run's arguments;
 *  - the timing seams. sim.c is compiled with SimFrame and MoveObjects
 *    renamed to st_SimFrame and st_MoveObjects, and tk_events.c with
 *    TclRealEval renamed to st_TclRealEval. Each wrapper calls the
 *    original. A frame's time runs from the start of SimFrame to the end
 *    of MoveObjects: the simulation work of one sim_loop pass, without
 *    sim_update's display work. The time spent in Tcl_Eval for UI calls
 *    inside that span is also recorded, because the port replaces those
 *    calls with stubs;
 *  - the screen: live figures every 64 frames, and the results at exit.
 *
 * Spike code, not part of core/ or platform/.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "types.h"
#include "mem.h"
#include "io.h"
#include "driver.h"
#include "filefunctions.h"
#include "filesystem.h"
#include "graphics.h"
#include "displayutils.h"
#include "controlpad.h"
#include "event.h"
#include "timerutils.h"
#include "debug.h"
#include "../armrefsim/rt/rt.h"
#include "expected.h"

extern int hl_main(int argc, char **argv);
extern int SimFrame(void);
extern int MoveObjects(void);
extern int TclRealEval(void *interp, char *cmd, int flags, char **termPtr);
extern short Fcycle;
extern short StartingYear;
extern long CityTime;
extern long TotalFunds;
extern int sim_loops;

/* The BUG-001 pad (spike/armrefsim/rt/bug001_pad.c). Nothing reads it,
   and the devkit links with -remove, which drops unreferenced data. This
   reference keeps it; the Makefile checks its address. */
extern short bug001_pad[];
short *st_keep_bug001_pad = bug001_pad;

#define SCREEN_W 320
#define SCREEN_H 240
#ifndef FRAMES_50_YEARS
#define FRAMES_50_YEARS 38400L   /* 48 CityTime steps a year, 16 frames each */
#endif
#ifdef ST_SLICE
/* spike/timeslice: a second task draws while the simulation runs. */
void sl_start(void);
void sl_report(int match, unsigned long sim_ms);
#endif
#define HASH_EVERY 768L          /* one hash line a game year */
#define HEAP_MARGIN (128L * 1024L)

/* ---- screen ----------------------------------------------------------- */

static ScreenContext sc;
static int scr_cur = 0;
static int scr_ok = 0;
static long heap_size = 0;

static void scr_fill(Color c)
{
  GrafCon gc;
  Rect r;
  r.rect_XLeft = 0;
  r.rect_YTop = 0;
  r.rect_XRight = SCREEN_W;
  r.rect_YBottom = SCREEN_H;
  SetFGPen(&gc, c);
  FillRect(sc.sc_BitmapItems[scr_cur], &gc, &r);
}

/* Text stays inside the CRT title-safe area: 16 px from the left and
   right of the 320x240 screen (36 characters of 8 px) and 16 px from the
   top. 23 rows of 9 px end at y = 222. Overscan hides the screen's edges
   on a TV, so nothing is drawn outside this. */
#define SAFE_X 16
#define SAFE_Y 16
#define ROW_H 9
#define SAFE_COLS 36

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

/* The other buffer is shown from the next vertical blank. Updates are at
   least 64 frames apart, so the buffer drawn next is never on screen. */
static void scr_show(void)
{
  DisplayScreen(sc.sc_Screens[scr_cur], 0);
  scr_cur = !scr_cur;
}

#define WHITE  MakeRGB15(31, 31, 31)
#define GREY   MakeRGB15(18, 18, 18)
#define YELLOW MakeRGB15(31, 31, 0)
#define GREEN  MakeRGB15(0, 31, 0)
#define RED    MakeRGB15(31, 6, 6)

/* ---- stack gauge ---------------------------------------------------- */

/* The build has no stack checks (-zpno_check_stack), so an overflow
   silently overwrites memory. main paints the unused stack; the results
   show how much of it was ever used. */
#define STACK_PAINT 0x5AA5C33CUL
static unsigned long *stk_lo, *stk_hi;

static void stack_paint(void)
{
  unsigned long here, *p;
  stk_hi = &here - 256;                          /* 1 KB below this frame */
  stk_lo = (unsigned long *)((char *)&here - ST_STACKSIZE + 8192);
  for (p = stk_lo; p < stk_hi; p++) *p = STACK_PAINT;
}

/* Bytes used below the paint's top; -1 if the paint is all gone. */
static long stack_used(void)
{
  unsigned long *p = stk_lo;
  if (p == NULL) return 0;
  while (p < stk_hi && *p == STACK_PAINT) p++;
  if (p == stk_lo) return -1L;
  return (long)((char *)stk_hi - (char *)p);
}

/* ---- console ---------------------------------------------------------- */

#define CON_LINES 6
#define CON_W 40
static char con_line[CON_LINES][CON_W];
static int con_n = 0;
static char con_cur[CON_W];
static int con_len = 0;
static int con_cont = 0;          /* current line continues a wrapped one */
static char last_hash[CON_W];     /* last "frame citytime funds hash" line */
static char rt_msg[CON_W];        /* first "rt:" error line, kept for the results */

static void con_end_line(void)
{
  int i;
  con_cur[con_len] = '\0';
  if (!con_cont && con_cur[0] >= '0' && con_cur[0] <= '9')
    strcpy(last_hash, con_cur);
  /* The runtime prints its error before the buffered output is flushed,
     so the error can scroll off; keep it. */
  if (rt_msg[0] == '\0' && strncmp(con_cur, "rt:", 3) == 0 &&
      strncmp(con_cur, "rt: exit", 8) != 0)
    strcpy(rt_msg, con_cur);
  if (con_n == CON_LINES) {
    for (i = 1; i < CON_LINES; i++) strcpy(con_line[i - 1], con_line[i]);
    con_n--;
  }
  strcpy(con_line[con_n++], con_cur);
  con_len = 0;
}

void rt_swi_write0(const char *s)
{
  kprintf("%s", s);
  for (; *s; s++) {
    if (*s == '\n') { con_end_line(); con_cont = 0; }
    else {
      con_cur[con_len++] = *s;
      if (con_len == SAFE_COLS) { con_end_line(); con_cont = 1; }   /* wrap */
    }
  }
}

/* ---- files ------------------------------------------------------------ */

#define MAX_FILES 16
typedef struct {
  int used;
  int is_dir;
  char *data;
  long size;
  long pos;
} StFile;
static StFile files[MAX_FILES];
static char open_fail[CON_W];     /* latest failed open, for the results */
static int open_most = 0;         /* most files open at once */

static void note_open_fail(const char *why, const char *name)
{
  sprintf(open_fail, "%.8s %.27s", why, name);
}

/* Opens read-only; the whole file is read into the heap. A directory
   opens with length 1 and refuses reads, which is how rt_posix.c tells
   a directory from a file. Returns a handle or -1. */
int rt_swi_open(const char *name, int mode)
{
  Item f, io;
  IOInfo info;
  FileStatus fs;
  StFile *sf = NULL;
  int h;
  long bs, blocks;

  if (mode != RT_OPEN_R && mode != RT_OPEN_RB) {
    note_open_fail("mode", name);
    return -1;
  }
  for (h = 0; h < MAX_FILES; h++)
    if (!files[h].used) { sf = &files[h]; break; }
  if (sf == NULL) { note_open_fail("no handle", name); return -1; }

  /* The sim builds "sim/res/" + "/stri.301"; POSIX ignores the doubled
     slash but OpenDiskFile fails on it. */
  {
    char path[256];
    const char *s = name;
    int k = 0;
    while (*s != '\0' && k < (int)sizeof path - 1) {
      if (!(*s == '/' && k > 0 && path[k - 1] == '/')) path[k++] = *s;
      s++;
    }
    path[k] = '\0';
    f = OpenDiskFile(path);
  }
  if (f < 0) { note_open_fail("open", name); return -1; }
  io = CreateIOReq(NULL, 0, f, 0);
  if (io < 0) { CloseDiskFile(f); note_open_fail("ioreq", name); return -1; }

  memset(&info, 0, sizeof info);
  memset(&fs, 0, sizeof fs);
  info.ioi_Command = CMD_STATUS;
  info.ioi_Recv.iob_Buffer = &fs;
  info.ioi_Recv.iob_Len = sizeof fs;
  if (DoIO(io, &info) < 0) { note_open_fail("status", name); goto fail; }

  sf->is_dir = (fs.fs.ds_DeviceFlagWord & FILE_IS_DIRECTORY) != 0;
  sf->pos = 0;
  sf->data = NULL;
  if (sf->is_dir) {
    sf->size = 1;
  } else {
    sf->size = (long)fs.fs_ByteCount;
    bs = (long)fs.fs.ds_DeviceBlockSize;
    blocks = (sf->size + bs - 1) / bs;
    if (blocks > 0) {
      sf->data = (char *)malloc((size_t)(blocks * bs));
      if (sf->data == NULL) goto fail;
      memset(&info, 0, sizeof info);
      info.ioi_Command = CMD_READ;
      info.ioi_Offset = 0;
      info.ioi_Recv.iob_Buffer = sf->data;
      info.ioi_Recv.iob_Len = (int32)(blocks * bs);
      if (DoIO(io, &info) < 0) {
        free(sf->data);
        note_open_fail("read", name);
        goto fail;
      }
    }
  }
  DeleteIOReq(io);
  CloseDiskFile(f);
  sf->used = 1;
  {
    int i, k = 0;
    for (i = 0; i < MAX_FILES; i++) k += files[i].used;
    if (k > open_most) open_most = k;
  }
  return h;

fail:
  DeleteIOReq(io);
  CloseDiskFile(f);
  return -1;
}

static StFile *st_file(int h)
{
  if (h < 0 || h >= MAX_FILES || !files[h].used) return NULL;
  return &files[h];
}

int rt_swi_close(int h)
{
  StFile *sf = st_file(h);
  if (sf == NULL) return -1;
  if (sf->data != NULL) free(sf->data);
  sf->used = 0;
  return 0;
}

/* Returns the number of bytes NOT read, as the Demon SWI does. */
int rt_swi_read(int h, void *buf, unsigned int len)
{
  StFile *sf = st_file(h);
  long n;
  if (sf == NULL || sf->is_dir) return (int)len;
  n = sf->size - sf->pos;
  if (n > (long)len) n = (long)len;
  if (n > 0) {
    memcpy(buf, sf->data + sf->pos, (size_t)n);
    sf->pos += n;
  }
  return (int)(len - (unsigned int)n);
}

/* Nothing is opened for writing. */
int rt_swi_write(int h, const void *buf, unsigned int len)
{
  (void)h; (void)buf;
  return (int)len;
}

int rt_swi_seek(int h, long pos)
{
  StFile *sf = st_file(h);
  if (sf == NULL || pos < 0 || pos > sf->size) return -1;
  sf->pos = pos;
  return 0;
}

long rt_swi_flen(int h)
{
  StFile *sf = st_file(h);
  return sf == NULL ? -1L : sf->size;
}

/* ---- timing ----------------------------------------------------------- */

static Item timer_io;
static int run_index;

static unsigned long now_us(void)
{
  u32 s, us;
  GetUSecTime(timer_io, &s, &us);
  return (unsigned long)s * 1000000UL + (unsigned long)us;
}

static int in_frame = 0;
static unsigned long t_start, t_tcl;

static unsigned long n_frames = 0;
static unsigned long sum_us = 0, sum_s = 0;
static unsigned long worst = 0, worst_frame = 0, worst_tcl = 0;
static unsigned long worst_notcl = 0;
static int worst_phase = 0;
static unsigned long phase_worst[16];
static unsigned long over8 = 0, over16 = 0, over33 = 0;

static void show_progress(int final);

int st_SimFrame(void)
{
  int r;
  in_frame = 1;
  t_tcl = 0;
  t_start = now_us();
  r = SimFrame();
  return r;
}

int st_MoveObjects(void)
{
  int r = MoveObjects();
  unsigned long t, notcl;
  int phase;

  if (!in_frame) return r;
  t = now_us() - t_start;
  in_frame = 0;
  notcl = t - t_tcl;
  phase = Fcycle & 15;
  n_frames++;
  sum_us += t;
  if (sum_us >= 1000000UL) { sum_s += sum_us / 1000000UL; sum_us %= 1000000UL; }
  if (t > worst) {
    worst = t; worst_frame = (unsigned long)sim_loops + 1;
    worst_tcl = t_tcl; worst_phase = phase;
  }
  if (notcl > worst_notcl) worst_notcl = notcl;
  if (t > phase_worst[phase]) phase_worst[phase] = t;
  if (t > 8000UL) over8++;
  if (t > 16667UL) over16++;
  if (t > 33333UL) over33++;
  if ((n_frames & 63UL) == 0) show_progress(0);
  return r;
}

int st_TclRealEval(void *interp, char *cmd, int flags, char **termPtr)
{
  unsigned long t0;
  int r;
  if (!in_frame) return TclRealEval(interp, cmd, flags, termPtr);
  t0 = now_us();
  r = TclRealEval(interp, cmd, flags, termPtr);
  t_tcl += now_us() - t0;
  return r;
}

/* "12.345" ms from microseconds. */
static char *ms(char *buf, unsigned long us)
{
  sprintf(buf, "%lu.%03lu", us / 1000UL, us % 1000UL);
  return buf;
}

/* "12.3" ms, rounded, for the phase table. */
static char *ms1(char *buf, unsigned long us)
{
  us += 50UL;
  sprintf(buf, "%lu.%lu", us / 1000UL, (us % 1000UL) / 100UL);
  return buf;
}

static void show_progress(int final)
{
  char line[64], a[16], b[16], c[16], d[16];
  unsigned long avg;
  int i;
  const StRun *run = &st_runs[run_index];

  if (!scr_ok) return;
#ifdef ST_SLICE
  if (final) {
    sl_report(strcmp(last_hash, run->expect) == 0,
              sum_s * 1000UL + sum_us / 1000UL);
  }
  return;
#endif
  scr_fill(MakeRGB15(0, 0, 0));
  sprintf(line, "Speed test: %s", run->label);
  scr_text(0, line, YELLOW);
  sprintf(line, "Frame %d/%ld yr %ld $%ld", sim_loops, FRAMES_50_YEARS,
          (long)StartingYear + CityTime / 48L, TotalFunds);
  scr_text(1, line, WHITE);
  {
    long su = stack_used();
    if (su < 0)
      sprintf(line, "Heap free %lu/%ldK Stack OVERFLOW",
              rt_heap_least_free() / 1024UL, heap_size / 1024L);
    else
      sprintf(line, "Heap free %lu/%ldK Stack %ld/%ldK",
              rt_heap_least_free() / 1024UL, heap_size / 1024L,
              su / 1024L, (long)ST_STACKSIZE / 1024L);
    scr_text(2, line, su < 0 ? RED : GREY);
  }
  avg = n_frames ? (sum_s * 1000UL + sum_us / 1000UL) * 1000UL / n_frames : 0UL;
  sprintf(line, "Avg %s ms  Worst %s ms", ms(a, avg), ms(b, worst));
  scr_text(3, line, WHITE);
  sprintf(line, "at frame %lu ph %d, Tcl UI %s", worst_frame,
          worst_phase, ms(c, worst_tcl));
  scr_text(4, line, GREY);
  sprintf(line, "Worst minus Tcl UI: %s ms", ms(d, worst_notcl));
  scr_text(5, line, WHITE);
  sprintf(line, "Over 8/16.7/33.3: %lu %lu %lu", over8, over16, over33);
  scr_text(6, line, WHITE);
  scr_text(8, "Worst by phase (ms):", GREY);
  for (i = 0; i < 16; i += 4) {
    sprintf(line, "%2d %-5s %2d %-5s %2d %-5s %2d %s",
            i, ms1(a, phase_worst[i]), i + 1, ms1(b, phase_worst[i + 1]),
            i + 2, ms1(c, phase_worst[i + 2]), i + 3, ms1(d, phase_worst[i + 3]));
    scr_text(9 + i / 4, line, WHITE);
  }
  if (final) {
    int match = strcmp(last_hash, run->expect) == 0;
    scr_text(14, "Last state line:", GREY);
    scr_text(15, last_hash[0] ? last_hash : "(none)", WHITE);
    sprintf(line, "gcc ref: %s", run->expect);
    scr_text(16, line, WHITE);
    scr_text(17, match ? "MATCH" : "DIFFERENT", match ? GREEN : RED);
    if (rt_msg[0]) scr_text(18, rt_msg, RED);
    sprintf(line, "Files open at most %d of %d", open_most, MAX_FILES);
    scr_text(21, line, GREY);
    if (open_fail[0]) scr_text(22, open_fail, RED);
    for (i = 0; i < con_n && i < 2; i++)
      scr_text(19 + i, con_line[con_n - 1 - i], GREY);
  }
  scr_show();
}

/* Called through exit(): the run is over. Shows the results on both
   buffers and stays there. */
void rt_swi_exit(void)
{
  Item vbl = GetVBLIOReq();
  if (con_len) con_end_line();
  show_progress(1);
#ifndef ST_SLICE
  show_progress(1);
#endif
  for (;;) WaitVBL(vbl, 60);
}

/* ---- menu and start --------------------------------------------------- */

static void menu_draw(int sel)
{
  char line[64];
  int i, first = sel - 8;
  if (first < 0) first = 0;
  if (first > ST_NRUNS - 17) first = ST_NRUNS - 17;
  if (first < 0) first = 0;
  scr_fill(MakeRGB15(0, 0, 0));
  scr_text(0, "Micropolis M0a speed test", YELLOW);
  scr_text(1, "Up/Down: choose  A/B/C: run", GREY);
  for (i = first; i < ST_NRUNS && i < first + 17; i++) {
    sprintf(line, "%c %s", i == sel ? '>' : ' ', st_runs[i].label);
    scr_text(3 + i - first, line, i == sel ? WHITE : GREY);
  }
  sprintf(line, "Heap %ld KB", heap_size / 1024L);
  scr_text(21, line, GREY);
  scr_show();
}

static int menu(void)
{
  int sel = 0;
  Item vbl = GetVBLIOReq();
  menu_draw(sel);
  for (;;) {
    u32 b = 0;
    WaitVBL(vbl, 1);
    DoControlPad(1, &b, 0);
    /* Any action button starts: emulators map the 3DO pad differently. */
    if (b & (ControlA | ControlB | ControlC | ControlStart)) return sel;
    if (b & ControlDown) { sel = (sel + 1) % ST_NRUNS; menu_draw(sel); }
    if (b & ControlUp) { sel = (sel + ST_NRUNS - 1) % ST_NRUNS; menu_draw(sel); }
  }
}

int main(int argc, char **argv)
{
  static char *args[16];
  char frames[16], every[16];
  long size;
  char *heap = NULL;
  int n = 0;

  (void)argc; (void)argv;
  stack_paint();

  /* Heap for the runtime's malloc: the largest DRAM block, less a
     margin for Portfolio. This comes first. rt_malloc.c's malloc and
     free replace Portfolio's in this link, so the library calls below
     (CreateBasicDisplay and the rest) already allocate from it; before
     rt_heap_init its free list is empty and malloc stops the run. The
     screens themselves are VRAM, which this DRAM block leaves alone. */
  for (size = 1536L * 1024L; size >= 256L * 1024L; size -= 32L * 1024L) {
    heap = (char *)AllocMem(size, MEMTYPE_DRAM);
    if (heap != NULL) break;
  }
  if (heap == NULL) { kprintf("speed test: no memory\n"); return 1; }
  FreeMem(heap, size);
  size -= HEAP_MARGIN;
  heap = (char *)AllocMem(size, MEMTYPE_DRAM);
  if (heap == NULL) { kprintf("speed test: no memory\n"); return 1; }
  rt_heap_init(heap, heap + size);
  rt_stdio_init(NULL);
  heap_size = size;
  kprintf("speed test: heap %ld bytes\n", size);

#ifndef ST_SLICE   /* there the display task owns the screens */
  if (CreateBasicDisplay(&sc, DI_TYPE_DEFAULT, 2) < 0) return 1;
#endif
  scr_ok = 1;
  InitControlPad(1);
  timer_io = GetTimerIOReq();

#ifdef ST_SLICE
  while (strcmp(st_runs[run_index].arg, "sim/cities/kobe.cty") != 0)
    run_index++;
  sl_start();
#else
  run_index = menu();
#endif

  sprintf(frames, "%ld", FRAMES_50_YEARS);
  sprintf(every, "%ld", HASH_EVERY);
  args[n++] = "refsim";
  args[n++] = "-H"; args[n++] = "sim";
  args[n++] = "-T"; args[n++] = "sim/headless.tcl";
  args[n++] = "-S"; args[n++] = "7";
  args[n++] = (char *)st_runs[run_index].opt;
  args[n++] = (char *)st_runs[run_index].arg;
  args[n++] = "-f"; args[n++] = frames;
  args[n++] = "-e"; args[n++] = every;
  args[n] = NULL;
  show_progress(0);
  exit(hl_main(n, args));
  return 0;
}
