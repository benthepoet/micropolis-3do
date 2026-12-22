/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Test mode: the runner task (tmrun on the disc).
 *
 * It runs the port: the script runner of platform/runner, as Tier 1 runs
 * it on the PC. The launcher starts one runner per script, so every
 * script starts from a fresh process, as on the PC.
 *
 *   tmrun PORT PLANT portsim-arguments...
 *
 * PORT is the launcher's message port. PLANT is "none", or a planted
 * failure for the launcher's own tests: "undef:N" runs an undefined
 * instruction as frame N starts, "check:N" fails a check (GameFatal, the
 * port's assert) there, and "diff:N" changes the last digit of the
 * result file's "F N" line, as a wrong state would.
 *
 * It provides the runtime's I/O primitives (spike/armrefsim/rt/rt.h) on
 * Portfolio: files are read whole from the disc, nothing is written, and
 * console text goes to kprintf, which is the result channel in the
 * emulator (tools/emu/scriptcheck.py), and to the launcher a line at a
 * time. core/sim.c is compiled with SimFrame renamed to tm_SimFrame, which
 * reports each frame to the launcher before running it.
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
#include "debug.h"
#include "timerutils.h"
#include "../../spike/armrefsim/rt/rt.h"
#include "tm_msg.h"

extern int hl_main(int argc, char **argv);
extern void SimFrame(void);
extern void animateTiles(void);
extern long CityTime, TotalFunds, CityPop;     /* as core/sim.h has them */
extern short StartingYear, Fcycle;
extern void GameFatal(const char *msg);
extern int sim_loops;

#define HEAP_MARGIN (128L * 1024L)

/* ---- the launcher ----------------------------------------------------- */

static Item parent_port = -1, reply_port = -1, msg = -1;
static TmPacket pkt;

static void send(long kind, long frame, const char *text)
{
  pkt.kind = kind;
  pkt.frame = frame;
  strncpy(pkt.text, text, TM_TEXT);
  pkt.text[TM_TEXT] = '\0';
  if (msg < 0) return;
  if (SendMsg(parent_port, msg, &pkt, (int32)sizeof pkt) < 0) return;
  WaitPort(reply_port, msg);
}

/* ---- planted failures ------------------------------------------------- */

static int plant_kind = 0;               /* 0 none, 1 undef, 2 check, 3 diff */
static long plant_frame = 0;

/* An ARM instruction that is undefined on every ARM: 0xE7F000F0. */
static const unsigned long undef_code[2] = { 0xE7F000F0UL, 0xE1A0F00EUL };

/* ---- times ------------------------------------------------------------ */

static Item timer_io;

static unsigned long now_us(void)
{
  u32 s, us;
  GetUSecTime(timer_io, &s, &us);
  return (unsigned long)s * 1000000UL + (unsigned long)us;
}

static void add_time(int part, unsigned long us)
{
  TmTime *t = &pkt.times[part];
  t->count++;
  t->sum += us;
  if (us > t->worst) t->worst = us;
}

/* core/w_editor.c is built to call this in place of animateTiles. */
void tm_animateTiles(void)
{
  unsigned long t = now_us();
  animateTiles();
  add_time(TM_ANIMATE, now_us() - t);
}

void tm_SimFrame(void)
{
  long frame = (long)sim_loops + 1;
  unsigned long t;
  short cycle = Fcycle;

  /* The last frame's result line, if any: now, not when the buffer fills,
     so that the launcher shows it and a crash in this frame doesn't
     lose it. */
  fflush(stdout);
  pkt.city_time = CityTime;
  pkt.year = StartingYear;
  pkt.funds = TotalFunds;
  pkt.population = CityPop;
  send(TM_FRAME, frame, "");
  if ((plant_kind == 1 || plant_kind == 2) && frame == plant_frame) {
    if (plant_kind == 1) ((void (*)(void))undef_code)();
    else GameFatal("planted check failed");
  }
  t = now_us();
  SimFrame();
  t = now_us() - t;
  /* At speeds 1 and 2 most frames run no phase. */
  if (Fcycle != cycle) add_time(Fcycle & 15, t);
}

/* ---- console ---------------------------------------------------------- */

#define LINE_MAX 1024
static char line[LINE_MAX];
static int line_len = 0;

/* Each line goes to kprintf whole and to the launcher cut to TM_TEXT.
   A line longer than LINE_MAX goes to kprintf in pieces. */
static void line_end(void)
{
  line[line_len] = '\0';
  if (plant_kind == 3 && line[0] == 'F' && line[1] == ' ' &&
      strtol(line + 2, NULL, 10) == plant_frame && line_len > 0) {
    char *c = &line[line_len - 1];
    *c = (char)(*c == '0' ? '1' : '0');
  }
  kprintf("%s\n", line);
  send(TM_LINE, (long)sim_loops, line);
  line_len = 0;
}

void rt_swi_write0(const char *s)
{
  for (; *s; s++) {
    if (*s == '\n') line_end();
    else {
      if (line_len == LINE_MAX - 1) {
        line[line_len] = '\0';
        kprintf("%s", line);
        line_len = 0;
      }
      line[line_len++] = *s;
    }
  }
}

/* rt_core.c's exit has printed "rt: exit N". The task ends here. */
void rt_swi_exit(void)
{
  if (line_len) line_end();
  send(TM_TIMES, (long)sim_loops, "");
  DeleteItem(CURRENTTASK->t.n_Item);
  for (;;) ;
}

/* ---- files (as spike/fz1speed/st3do.c) -------------------------------- */

#define MAX_FILES 16
typedef struct {
  int used;
  int is_dir;
  char *data;
  long size;
  long pos;
} TmFile;
static TmFile files[MAX_FILES];

/* Opens read-only; the whole file is read into the heap. A directory
   opens with length 1 and refuses reads, which is how rt_posix.c tells
   a directory from a file. Returns a handle or -1. */
int rt_swi_open(const char *name, int mode)
{
  Item f, io;
  IOInfo info;
  FileStatus fs;
  TmFile *tf = NULL;
  int h;
  long bs, blocks;
  char path[256];
  const char *s = name;
  int k = 0;

  if (mode != RT_OPEN_R && mode != RT_OPEN_RB) return -1;
  for (h = 0; h < MAX_FILES; h++)
    if (!files[h].used) { tf = &files[h]; break; }
  if (tf == NULL) return -1;

  /* "res/" + "/stri.301": POSIX ignores the doubled slash, but
     OpenDiskFile fails on it. */
  while (*s != '\0' && k < (int)sizeof path - 1) {
    if (!(*s == '/' && k > 0 && path[k - 1] == '/')) path[k++] = *s;
    s++;
  }
  path[k] = '\0';
  f = OpenDiskFile(path);
  if (f < 0) return -1;
  io = CreateIOReq(NULL, 0, f, 0);
  if (io < 0) { CloseDiskFile(f); return -1; }

  memset(&info, 0, sizeof info);
  memset(&fs, 0, sizeof fs);
  info.ioi_Command = CMD_STATUS;
  info.ioi_Recv.iob_Buffer = &fs;
  info.ioi_Recv.iob_Len = sizeof fs;
  if (DoIO(io, &info) < 0) goto fail;

  tf->is_dir = (fs.fs.ds_DeviceFlagWord & FILE_IS_DIRECTORY) != 0;
  tf->pos = 0;
  tf->data = NULL;
  if (tf->is_dir) {
    tf->size = 1;
  } else {
    tf->size = (long)fs.fs_ByteCount;
    bs = (long)fs.fs.ds_DeviceBlockSize;
    blocks = (tf->size + bs - 1) / bs;
    if (blocks > 0) {
      tf->data = (char *)malloc((size_t)(blocks * bs));
      if (tf->data == NULL) goto fail;
      memset(&info, 0, sizeof info);
      info.ioi_Command = CMD_READ;
      info.ioi_Offset = 0;
      info.ioi_Recv.iob_Buffer = tf->data;
      info.ioi_Recv.iob_Len = (int32)(blocks * bs);
      if (DoIO(io, &info) < 0) { free(tf->data); goto fail; }
    }
  }
  DeleteIOReq(io);
  CloseDiskFile(f);
  tf->used = 1;
  return h;

fail:
  DeleteIOReq(io);
  CloseDiskFile(f);
  return -1;
}

static TmFile *tm_file(int h)
{
  if (h < 0 || h >= MAX_FILES || !files[h].used) return NULL;
  return &files[h];
}

int rt_swi_close(int h)
{
  TmFile *tf = tm_file(h);
  if (tf == NULL) return -1;
  if (tf->data != NULL) free(tf->data);
  tf->used = 0;
  return 0;
}

/* Returns the number of bytes NOT read, as the Demon SWI does. */
int rt_swi_read(int h, void *buf, unsigned int len)
{
  TmFile *tf = tm_file(h);
  long n;
  if (tf == NULL || tf->is_dir) return (int)len;
  n = tf->size - tf->pos;
  if (n > (long)len) n = (long)len;
  if (n > 0) {
    memcpy(buf, tf->data + tf->pos, (size_t)n);
    tf->pos += n;
  }
  return (int)(len - (unsigned int)n);
}

/* Nothing is opened for writing: test mode never writes (no NVRAM). A
   write is refused, which the runtime reports as an error, and said on
   the console once so that the launcher shows it. */
int rt_swi_write(int h, const void *buf, unsigned int len)
{
  static int said = 0;
  (void)h; (void)buf;
  if (!said) { said = 1; rt_swi_write0("tmrun: file write refused (test mode never writes)\n"); }
  return (int)len;
}

int rt_swi_seek(int h, long pos)
{
  TmFile *tf = tm_file(h);
  if (tf == NULL || pos < 0 || pos > tf->size) return -1;
  tf->pos = pos;
  return 0;
}

long rt_swi_flen(int h)
{
  TmFile *tf = tm_file(h);
  return tf == NULL ? -1L : tf->size;
}

/* The runtime's gettimeofday calls this. The port never reads the clock:
   a run that does has failed. */
struct timeval;
int __wrap_gettimeofday(struct timeval *tv, void *tz)
{
  (void)tv; (void)tz;
  GameFatal("the clock was read");
  return -1;
}

/* ---- start ------------------------------------------------------------ */

int main(int argc, char **argv)
{
  static char *args[24];
  long size;
  char *heap = NULL;
  int i, n = 0;

  if (argc < 4) { kprintf("tmrun: usage: tmrun PORT PLANT args...\n"); return 1; }
  parent_port = (Item)strtol(argv[1], NULL, 10);
  if (!strncmp(argv[2], "undef:", 6)) {
    plant_kind = 1; plant_frame = strtol(argv[2] + 6, NULL, 10);
  } else if (!strncmp(argv[2], "check:", 6)) {
    plant_kind = 2; plant_frame = strtol(argv[2] + 6, NULL, 10);
  } else if (!strncmp(argv[2], "diff:", 5)) {
    plant_kind = 3; plant_frame = strtol(argv[2] + 5, NULL, 10);
  }

  /* Heap for the runtime's malloc: the largest DRAM block, less a
     margin for Portfolio. rt_malloc.c's malloc replaces Portfolio's in
     this link, so this comes before anything that allocates. */
  for (size = 1536L * 1024L; size >= 256L * 1024L; size -= 32L * 1024L) {
    heap = (char *)AllocMem(size, MEMTYPE_DRAM);
    if (heap != NULL) break;
  }
  if (heap == NULL) { kprintf("tmrun: no memory\n"); return 1; }
  FreeMem(heap, size);
  size -= HEAP_MARGIN;
  heap = (char *)AllocMem(size, MEMTYPE_DRAM);
  if (heap == NULL) { kprintf("tmrun: no memory\n"); return 1; }
  rt_heap_init(heap, heap + size);
  rt_stdio_init(NULL);

  timer_io = GetTimerIOReq();
  reply_port = CreateMsgPort(NULL, 0, 0);
  if (reply_port >= 0) msg = CreateMsg(NULL, 0, reply_port);
  if (msg < 0) kprintf("tmrun: no message to the launcher\n");

  args[n++] = "portsim";
  for (i = 3; i < argc && n < 23; i++) args[n++] = argv[i];
  args[n] = NULL;
  exit(hl_main(n, args));
  return 0;
}
