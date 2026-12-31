/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Headless reference: startup and frame loop.
 *
 * Part of the reviewed patch layer (ref/patches/README.md).
 *
 * Replaces upstream main() (renamed upstream_main at build time) and
 * tk_main(). It runs the same startup steps in the same order, minus the
 * X11 windows:
 *
 *   main():    parse -s / -l / -g / level the way upstream does, env_init()
 *   tk_main(): create the interpreter, register the Tcl commands
 *              (sim_command_init ... sprite_command_init), MakeNewSim(),
 *              source the UI script (headless.tcl instead of
 *              micropolis.tcl), sim_init(), then Eval UIStartMicropolis
 *   Tk_MainLoop(): hl_do_one_event() until the frame count is reached
 *
 * A frame is one completed sim_loop() (sim_loops increments). The state
 * hash is printed after each frame.
 *
 * Display views. The pinned source uses the simulation's random-number
 * generator from display code: DoUpdateEditor and DoUpdateMap each call
 * Rand(16) twice per ShakeNow level while the screen shakes. Animation
 * also runs only from DoUpdateEditor. So the view setup is part of the
 * simulation. The headless reference creates the default single-player
 * layout, one editor view and one map view, both visible, on a colour
 * display, with InitNewView's defaults. Their type is -1 so no pixels
 * are drawn. Everything else in DoUpdateEditor and DoUpdateMap runs as
 * written. The stub spec (docs/STUB_SPEC.md, M0b) owns this choice.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sim.h"
#include "headless.h"
#include "mps.h"

extern int sim_loops;
extern int Startup, StartupGameLevel;
extern char *StartupName;
extern void env_init(void);
extern void sim_init(void);
extern int Eval(char *buf);
extern Sim *MakeNewSim(void);
extern int sim_command_init(), map_command_init(), editor_command_init();
extern int graph_command_init(), date_command_init(), sprite_command_init();
extern int DoNewEditor(SimView *view), DoNewMap(SimView *view);
extern int DoAdjustPan(SimView *view);
extern int AllocTiles(SimView *view);
extern int DoEditorCmd(ClientData, Tcl_Interp *, int, char **);
extern int DoMapCmd(ClientData, Tcl_Interp *, int, char **);
extern int EventuallyRedrawView(SimView *view);
extern int DoUpdateMap(SimView *view);
extern int SeedRand(int seed);
extern int sim_rand(void);

static FILE *calllog_fp = NULL;
static unsigned long seed_value = 1;

void hl_fatal(char *msg)
{
  fprintf(stderr, "refsim: fatal: %s (frame %d)\n", msg, sim_loops);
  exit(2);
}

/* Called for every Tcl_Eval the game makes (see tk_events.c). */
void hl_calllog(char *cmd)
{
  static const unsigned char nl = '\n';
  hl_calllog_hash = hl_hash_bytes(hl_calllog_hash,
                                  (const unsigned char *)cmd,
                                  (unsigned long)strlen(cmd));
  hl_calllog_hash = hl_hash_bytes(hl_calllog_hash, &nl, 1);
  if (calllog_fp != NULL) {
    fprintf(calllog_fp, "%d\t%s\n", sim_loops, cmd);
  }
}

/*
 * Seed seam. Upstream seeds from the clock:
 *   SeedRand(time.tv_usec ^ time.tv_sec ^ sim_rand());
 * The headless reference replaces only the clock part with the script's
 * seed. The sim_rand() call stays, so the generator steps exactly as
 * upstream does.
 */
int __wrap_RandomlySeedRand(void)
{
  int r = sim_rand();
  SeedRand((int)(seed_value ^ (unsigned long)r));
  return 0;
}

/* ---- fake display and views ------------------------------------------ */

static TkWindow *new_fake_tkwin(void)
{
  return (TkWindow *)calloc(1, sizeof(TkWindow));
}

static XDisplay *fake_display(void)
{
  static XDisplay *xd = NULL;
  int i;

  if (xd != NULL) return xd;
  xd = (XDisplay *)calloc(1, sizeof(XDisplay));
  xd->references = 0;
  xd->depth = 8;
  xd->color = 1;                 /* colour display: no dithering */
  xd->shared = 1;
  xd->pixels = (int *)calloc(16, sizeof(int));
  /* DrawSprite reads objects[type][frame]. */
  xd->objects = (Pixmap **)calloc(OBJN + 8, sizeof(Pixmap *));
  for (i = 0; i < OBJN + 8; i++) {
    xd->objects[i] = (Pixmap *)calloc(64, sizeof(Pixmap));
  }
  /* w_x.c FindXDisplay puts every display on XDisplays (w_x.c:482).
     ReallyStartMicropolisTimer applies the 50 ms rest for NeedRest and
     ShakeNow only inside its loop over that list (w_tk.c:603-617), so
     without this the reference never rests. Its Tk display has no
     button window and no grab, as when no mouse button is held. The
     list's other readers, UpdateFlush's XFlush/XSync loops, reach the
     stubs in toolkit_stubs.c. */
  xd->tkDisplay = (TkDisplay *)calloc(1, sizeof(TkDisplay));
  xd->next = XDisplays;
  XDisplays = xd;
  return xd;
}

/* w_x.c InitNewView's field defaults and initial geometry, plus
   type = -1. The view starts invisible, as InitNewView leaves it
   (w_x.c:530); the creation commands below make it visible. */
static SimView *new_fake_view(char *title, int class, int w, int h)
{
  SimView *view = (SimView *)calloc(1, sizeof(SimView));

  view->title = title;
  view->type = -1;               /* draw nothing */
  view->class = class;
  view->visible = 0;
  view->map_state = ALMAP;
  view->show_editors = 1;
  view->tool_x_const = view->tool_y_const = -1;
  view->tool_state = dozeState;
  view->tool_state_save = -1;
  view->show_me = 1;
  view->w_width = view->w_height = 16;
  view->i_width = w; view->i_height = h;
  view->auto_speed = 75;
  view->sound = 1;
  view->show_overlay = 1;
  view->pixels = (int *)calloc(16, sizeof(int));
  view->tkwin = (Tk_Window)new_fake_tkwin();
  view->x = fake_display();
  view->x->references++;
  /* A view's window shares its display's TkDisplay, as FindXDisplay
     takes it from the window (w_x.c:300). ChalkStart reads its
     lastEventTime (w_tool.c:1324-1325); it stays 0, and with
     MOTIONBUFFER undefined the times it stores are never read. Only
     views get it: MainWindow must not create the display at startup,
     because the display list decides when the timer rests
     (fake_display). */
  ((TkWindow *)view->tkwin)->dispPtr = view->x->tkDisplay;

  /* The geometry InitNewView ends with (w_x.c:608-612):
       if (w == EDITOR_W) w = 256; if (h == EDITOR_H) h = 256;
       view->pan_x = w / 2; view->pan_y = h / 2;
       DoResizeView(view, w, h);
     DoResizeView can't run headless: it needs X pixmaps, and with the
     stubbed XCreatePixmap it would call sim_exit. So its size fields are
     set here exactly as it sets them (w_x.c:726-752), and its last
     editor steps, AllocTiles and DoAdjustPan (w_x.c:1051-1054), run as
     written. AllocTiles only allocates the view's tile cache, which
     DoAdjustPan copies whenever a pan moves the view. */
  if (w == EDITOR_W) w = 256;
  if (h == EDITOR_H) h = 256;
  view->pan_x = w / 2; view->pan_y = h / 2;
  view->w_width = w;
  view->w_height = h;
  if (class == Map_Class) {
    view->m_width = w;
    view->m_height = h;
  } else {
    view->m_width = (w + 31) & (~15);
    view->m_height = (h + 31) & (~15);
    AllocTiles(view);
    DoAdjustPan(view);
  }
  return view;
}

/* Tk_PathName(view->tkwin), which UI callbacks such as UISetToolState
   and UISetMapState pass to Tcl. Not strdup, which is not C89: the speed
   disc builds this file with Norcroft. The copy lives as long as the
   view, which is never destroyed. */
static void set_path_name(SimView *view, char *path)
{
  char *p = (char *)malloc(strlen(path) + 1);
  strcpy(p, path);
  ((TkWindow *)view->tkwin)->pathName = p;
}

/*
 * Tcl: headless_new_editor path, headless_new_map path. They stand in for
 * upstream's `editorview path` and `mapview path` widget commands
 * (TileViewCmd, w_tk.c:127-220), with the same steps in the same order:
 *   - register `path` as the view's widget command (DoEditorCmd or
 *     DoMapCmd), so the window scripts' `$view ...` commands reach the
 *     same C code as upstream;
 *   - InitNewView (new_fake_view above), then DoNewEditor or DoNewMap;
 *   - ConfigureTileView's EventuallyRedrawView. The fake window is never
 *     mapped, so the queued DisplayTileView does nothing (w_tk.c:309);
 *   - for a map, `invalid = update = 1; DoUpdateMap(view)`. The view is
 *     still invisible, as upstream's is, so DoUpdateMap only counts the
 *     update and returns (w_map.c:347-353).
 * Then the view is made visible. Upstream does that when Tk maps the
 * window: the window scripts bind <Map> to `$view Visible 1`
 * (weditor.tcl:89, wmap.tcl:81). The headless reference has no window
 * system, so it maps each window as soon as it is created.
 *
 * The widget options the window scripts pass (`-font`) are not taken.
 * ConfigureTileView applies them to the font and to a geometry request,
 * both of which only draw or lay out the window.
 *
 * The rest of each window script (weditor.tcl, wmap.tcl) is mirrored in
 * headless.tcl as MakeWindow.editor and MakeWindow.map.
 */
static int cmd_new_editor(ClientData cd, Tcl_Interp *interp, int argc,
                          char **argv)
{
  SimView *view;
  (void)cd;
  if (argc != 2) {
    interp->result = "headless_new_editor: usage headless_new_editor path";
    return TCL_ERROR;
  }
  view = new_fake_view("MicropolisEditor", Editor_Class, EDITOR_W, EDITOR_H);
  set_path_name(view, argv[1]);
  Tcl_CreateCommand(interp, argv[1], DoEditorCmd, (ClientData)view,
                    (void (*)())NULL);
  DoNewEditor(view);
  EventuallyRedrawView(view);
  view->visible = 1;             /* <Map>: see above */
  interp->result = "";
  return TCL_OK;
}

static int cmd_new_map(ClientData cd, Tcl_Interp *interp, int argc,
                       char **argv)
{
  SimView *view;
  (void)cd;
  if (argc != 2) {
    interp->result = "headless_new_map: usage headless_new_map path";
    return TCL_ERROR;
  }
  view = new_fake_view("MicropolisMap", Map_Class, MAP_W, MAP_H);
  set_path_name(view, argv[1]);
  Tcl_CreateCommand(interp, argv[1], DoMapCmd, (ClientData)view,
                    (void (*)())NULL);
  DoNewMap(view);
  EventuallyRedrawView(view);
  view->invalid = 1;
  view->update = 1;
  DoUpdateMap(view);
  view->visible = 1;             /* <Map>: see above */
  interp->result = "";
  return TCL_OK;
}

/* Tcl: update / update idletasks. No X events, so both drain the idle
   queue; timers are not due because the virtual clock has not moved. */
static int cmd_update(ClientData cd, Tcl_Interp *interp, int argc,
                      char **argv)
{
  (void)cd; (void)argc; (void)argv;
  while (hl_run_idle()) {
  }
  interp->result = "";
  return TCL_OK;
}

/* Tcl: after ms script - Tk's `after`, on the virtual clock. The script
   runs at global level, as Tk does, and is not a game UI call, so it is
   not logged. */
static void after_proc(ClientData cd)
{
  char *script = (char *)cd;
  Tcl_GlobalEval(tk_mainInterp, script);
  free(script);
}

static int cmd_after(ClientData cd, Tcl_Interp *interp, int argc,
                     char **argv)
{
  char *script;
  int ms, i;
  unsigned long len = 0;

  (void)cd;
  if (argc < 3 || Tcl_GetInt(interp, argv[1], &ms) != TCL_OK) {
    interp->result = "headless after: usage after ms script";
    return TCL_ERROR;
  }
  for (i = 2; i < argc; i++) len += strlen(argv[i]) + 1;
  script = (char *)malloc(len + 1);
  script[0] = '\0';
  for (i = 2; i < argc; i++) {
    if (i > 2) strcat(script, " ");
    strcat(script, argv[i]);
  }
  Tk_CreateTimerHandler(ms, after_proc, (ClientData)script);
  interp->result = "";
  return TCL_OK;
}

/* ---- scripts (docs/SCRIPT_FORMAT.md) ---------------------------------- */

static MpsScript scr;
static long next_ev = 0;
static unsigned long chain = 0;
static long last_written = -1;
/* The values the chain took for the last frame, for finish(): a stop's
   final F line shows what the chain covered, not the state after that
   frame's events. */
static long last_city_time, last_funds;
/* -a: an F line every frame. -D N -O file: dump the state at the end of
   frame N, before its events (tests/harness/README.md, "Dump tool"). */
static int all_frames = 0;
static long dump_frame = -1;
static char *dump_path = NULL;
static unsigned long last_state, last_calls;
static char stop_why[300];
static char editor_view[256];
static const char *sim_home;       /* -H, for the cities */

static int read_file(const char *path, char **buf, long *len)
{
  FILE *f = fopen(path, "rb");
  long n;
  *buf = NULL;
  if (f == NULL) return -1;
  if (fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) < 0) {
    fclose(f);
    return -1;
  }
  rewind(f);
  *buf = (char *)malloc((size_t)n + 1);
  if (*buf == NULL) {
    fclose(f);
    return -1;
  }
  if (fread(*buf, 1, (size_t)n, f) != (size_t)n) {
    free(*buf);
    *buf = NULL;
    fclose(f);
    return -1;
  }
  fclose(f);
  *len = n;
  return 0;
}

/* Runs one UI action. Tcl_GlobalEval is Tcl's own entry point, renamed to
   TclRealEval inside Tcl, so the action itself is not a logged game
   callback. The call-log file gets a comment line for reading, which is
   not hashed. */
static int run_tcl(MpsEvent *e, char *cmd)
{
  if (calllog_fp != NULL) {
    fprintf(calllog_fp, "%d\t# script line %d: %s\n", sim_loops,
            e != NULL ? e->line : 0, cmd);
  }
  if (Tcl_GlobalEval(tk_mainInterp, cmd) != TCL_OK) {
    sprintf(stop_why, "script-error line %d: tcl: %.200s",
            e != NULL ? e->line : 0, tk_mainInterp->result);
    return -1;
  }
  return 0;
}

/* World pixels to the editor view's coordinates: the inverse of
   ViewToPixelCoords (w_x.c:123-140). A point outside the tiles the view
   shows would be clamped there, so it is a script error instead. */
static int view_xy(MpsEvent *e, int *vx, int *vy)
{
  SimView *v = sim->editor;
  long tx = e->a >> 4, ty = e->b >> 4;

  if (tx < v->tile_x || tx >= v->tile_x + v->tile_width ||
      ty < v->tile_y || ty >= v->tile_y + v->tile_height) {
    sprintf(stop_why, "script-error line %d: %ld %ld is outside the "
            "editor view (tiles %d-%d, %d-%d); pan first", e->line,
            e->a, e->b, v->tile_x, v->tile_x + v->tile_width - 1,
            v->tile_y, v->tile_y + v->tile_height - 1);
    return -1;
  }
  *vx = (int)(e->a - v->pan_x + (v->w_width >> 1));
  *vy = (int)(e->b - v->pan_y + (v->w_height >> 1));
  return 0;
}

/* A 0/1 flag headless.tcl keeps. */
static int tcl_flag(char *name)
{
  char *v = Tcl_GetVar(tk_mainInterp, name, TCL_GLOBAL_ONLY);
  if (v == NULL) hl_fatal("headless.tcl flag missing");
  return strcmp(v, "0") != 0;
}

/* STUB_SPEC, sections 4 and 12: while the budget is open, only its own
   controls work; its sliders and answers need it open; and only another
   game follows a lost one. Returns -1, with stop_why set, if e breaks that. */
static int check_dialogs(MpsEvent *e)
{
  int open = tcl_flag("BudgetsVisible");
  int needs_open = e->kind == MPS_EV_FUND ||
                   (e->kind == MPS_EV_BUDGET && e->a != MPS_BUD_OPEN);
  int allowed = needs_open || e->kind == MPS_EV_TAX ||
                (e->kind == MPS_EV_OPTION && e->a == MPS_OPT_AUTOBUDGET);

  if (tcl_flag("HeadlessLost") && e->kind != MPS_EV_START) {
    sprintf(stop_why, "script-error line %d: event after losing", e->line);
    return -1;
  }
  if (needs_open && !open) {
    sprintf(stop_why, "script-error line %d: the budget is not open",
            e->line);
    return -1;
  }
  if (open && !allowed) {
    sprintf(stop_why, "script-error line %d: the budget is open", e->line);
    return -1;
  }
  return 0;
}

static int run_event(MpsEvent *e)
{
  char cmd[512];
  int vx, vy;

  if (check_dialogs(e)) return -1;

  switch (e->kind) {
  case MPS_EV_TOOL:
    sprintf(cmd, "EditorSetTool [WindowLink .head0.editor] %ld", e->a);
    break;
  case MPS_EV_PAN:
    sprintf(cmd, "PanView %s %ld %ld", editor_view, e->a, e->b);
    break;
  case MPS_EV_DOWN:
  case MPS_EV_CDOWN:
    if (view_xy(e, &vx, &vy)) return -1;
    sprintf(cmd, "EditorToolDown %s %s %d %d",
            e->kind == MPS_EV_DOWN ? "none" : "constrain", editor_view,
            vx, vy);
    break;
  case MPS_EV_DRAG:
    if (view_xy(e, &vx, &vy)) return -1;
    sprintf(cmd, "EditorToolDrag %s %d %d", editor_view, vx, vy);
    break;
  case MPS_EV_UP:
    if (view_xy(e, &vx, &vy)) return -1;
    sprintf(cmd, "EditorToolUp %s %d %d", editor_view, vx, vy);
    break;
  case MPS_EV_TAX:
    sprintf(cmd, "SetTaxRate %ld", e->a);
    break;
  case MPS_EV_FUND:
    sprintf(cmd, "HeadlessFund %s %ld", mps_fund_name((int)e->a), e->b);
    break;
  case MPS_EV_BUDGET:
    sprintf(cmd, "HeadlessBudget %s", mps_budget_name((int)e->a));
    break;
  case MPS_EV_PRIORITY:
    sprintf(cmd, "HeadlessPriority %ld", e->a);
    break;
  case MPS_EV_SPEED:
    sprintf(cmd, "SetSpeedTime %ld", e->a);
    break;
  case MPS_EV_PAUSE:
    if (SimSpeed == 0) {
      sprintf(stop_why, "script-error line %d: pause while paused",
              e->line);
      return -1;
    }
    strcpy(cmd, "TogglePause");
    break;
  case MPS_EV_RESUME:
    if (SimSpeed != 0) {
      sprintf(stop_why, "script-error line %d: resume while running",
              e->line);
      return -1;
    }
    strcpy(cmd, "TogglePause");
    break;
  case MPS_EV_OPTION:
    sprintf(cmd, "HeadlessOption %s %ld", mps_opt_name((int)e->a), e->b);
    break;
  case MPS_EV_DISASTER:
    sprintf(cmd, "HeadlessDisaster %s", mps_disaster_name((int)e->a));
    break;
  case MPS_EV_START:
    if (e->a == MPS_START_SCENARIO) {
      sprintf(cmd, "HeadlessStart scenario %ld", e->b);
    } else if (e->a == MPS_START_GENERATE) {
      sprintf(cmd, "HeadlessStart generate %ld", e->b - 1);
    } else {
      if (strlen(sim_home) + MPS_CITY_MAX + 40 > sizeof cmd) {
        hl_fatal("simhome is too long");
      }
      sprintf(cmd, "HeadlessStart city {%s/cities/%s}", sim_home,
              scr.cities[e->b]);
    }
    break;
  default:
    sprintf(stop_why, "script-error line %d: unknown event kind %d",
            e->line, e->kind);
    return -1;
  }
  return run_tcl(e, cmd);
}

/* Frame 0: the header's settings, in SCRIPT_FORMAT section 3's order. */
static int run_header_settings(void)
{
  MpsEvent e;
  int i;

  memset(&e, 0, sizeof e);
  e.kind = MPS_EV_PRIORITY; e.a = scr.priority;
  if (run_event(&e)) return -1;
  e.kind = MPS_EV_SPEED; e.a = scr.speed;
  if (run_event(&e)) return -1;
  for (i = 0; i < MPS_NOPTS; i++) {
    e.kind = MPS_EV_OPTION; e.a = i; e.b = scr.opt[i];
    if (run_event(&e)) return -1;
  }
  return 0;
}

/* Runs the events at this frame boundary, then the header's standing
   answer if they left the budget open. Returns -1 to stop. */
static int run_events(long frame)
{
  while (next_ev < scr.nev && scr.ev[next_ev].frame == frame) {
    if (run_event(&scr.ev[next_ev])) return -1;
    next_ev++;
  }
  if (scr.answer != MPS_BUD_NONE && tcl_flag("BudgetsVisible")) {
    MpsEvent e;
    memset(&e, 0, sizeof e);
    e.kind = MPS_EV_BUDGET;
    e.a = scr.answer;
    e.line = scr.answer_line;
    if (run_event(&e)) return -1;
  }
  if (SimSpeed == 0 && next_ev < scr.nev) {
    sprintf(stop_why, "script-error line %d: event after %s",
            scr.ev[next_ev].line,
            tcl_flag("BudgetsVisible") ? "a budget with no answer"
                                       : "a pause with no resume");
    return -1;
  }
  return 0;
}

static void write_frame(void)
{
  last_city_time = (long)CityTime;
  last_funds = (long)TotalFunds;
  if (sim_loops == dump_frame) {
    FILE *fp = fopen(dump_path, "w");
    if (fp == NULL) { perror(dump_path); exit(1); }
    fprintf(fp, "# micropolis-dump 1\n# frame %d\n", sim_loops);
    last_state = hl_dump_state(fp);
    fclose(fp);
  } else {
    last_state = hl_hash_state();
  }
  last_calls = hl_calllog_hash;
  chain = mps_chain(chain, (unsigned long)sim_loops, last_state,
                    last_calls);
  if (all_frames || sim_loops % scr.every == 0 ||
      sim_loops == scr.frames) {
    printf("F %d %ld %ld %08lx %08lx\n", sim_loops, last_city_time,
           last_funds, last_state, last_calls);
    last_written = sim_loops;
  }
}

static void finish(const char *why)
{
  if (sim_loops > 0 && last_written != sim_loops) {
    printf("F %d %ld %ld %08lx %08lx\n", sim_loops, last_city_time,
           last_funds, last_state, last_calls);
  }
  printf("E %d %08lx %s\n", sim_loops, chain, why);
}

/* Reads and checks the script, and sets the start path from it. */
static void load_script(const char *path, const char *simhome,
                        char *sha_out)
{
  char *buf;
  long len;
  const char *base;
  size_t blen;

  if (read_file(path, &buf, &len)) {
    perror(path);
    exit(1);
  }
  mps_sha256_hex((const unsigned char *)buf, (unsigned long)len, sha_out);
  if (mps_parse(buf, len, &scr)) {
    fprintf(stderr, "refsim: %s: %s\n", path, scr.err);
    exit(1);
  }
  free(buf);
  base = strrchr(path, '/');
  base = base ? base + 1 : path;
  blen = strlen(base);
  if (blen < 5 || strcmp(base + blen - 4, ".mps") != 0 ||
      blen - 4 != strlen(scr.name) ||
      strncmp(base, scr.name, blen - 4) != 0) {
    fprintf(stderr, "refsim: %s: name %s does not match the file name\n",
            path, scr.name);
    exit(1);
  }
  seed_value = scr.seed;
  switch (scr.start) {
  case MPS_START_SCENARIO:
    Startup = scr.start_n;
    break;
  case MPS_START_CITY:
    Startup = -2;
    StartupName = (char *)malloc(strlen(simhome) + strlen(scr.city) + 9);
    sprintf(StartupName, "%s/cities/%s", simhome, scr.city);
    break;
  default:
    Startup = -1;
    StartupGameLevel = scr.start_n - 1;
    break;
  }
}

/* ---- main ------------------------------------------------------------- */

static void usage(void)
{
  fprintf(stderr,
    "usage: refsim -H simhome -T headless.tcl [options]\n"
    "  -s N        start scenario N (1-8)\n"
    "  -l file     load a .cty city\n"
    "  -g          generate a new city\n"
    "  -L level    game level 1-3 (new city only)\n"
    "  -S seed     seed replacing the clock in RandomlySeedRand\n"
    "  -f frames   number of frames to run (default 100)\n"
    "  -e every    print the hash every N frames (default 1)\n"
    "  -c file     write the UI call log to file\n"
    "  -r file.mps run a test script and write its result file to stdout\n"
    "              (docs/SCRIPT_FORMAT.md); not with -s -l -g -L -S -f -e\n"
    "  -a          with -r: write an F line every frame\n"
    "  -D N        with -r and -O: dump the state at the end of frame N\n"
    "  -O file     the dump file for -D\n");
  exit(1);
}

int main(int argc, char **argv)
{
  char *simhome = NULL, *script = NULL, *mps = NULL;
  long frames = 100, every = 1;
  int classic = 0;
  char sha[65];
  int last_loops;
  int i;
  char buf[1024];

  for (i = 1; i < argc; i++) {
    char *a = argv[i];
    char *v = (i + 1 < argc) ? argv[i + 1] : NULL;
    if (!strcmp(a, "-H") && v) { simhome = v; i++; }
    else if (!strcmp(a, "-T") && v) { script = v; i++; }
    else if (!strcmp(a, "-s") && v) { Startup = atoi(v); i++; classic = 1; }
    else if (!strcmp(a, "-l") && v) { Startup = -2; StartupName = v; i++; classic = 1; }
    else if (!strcmp(a, "-g")) { Startup = -1; classic = 1; }
    else if (!strcmp(a, "-L") && v) { StartupGameLevel = atoi(v) - 1; i++; classic = 1; }
    else if (!strcmp(a, "-S") && v) { seed_value = strtoul(v, NULL, 0); i++; classic = 1; }
    else if (!strcmp(a, "-f") && v) { frames = atol(v); i++; classic = 1; }
    else if (!strcmp(a, "-e") && v) { every = atol(v); i++; classic = 1; }
    else if (!strcmp(a, "-r") && v) { mps = v; i++; }
    else if (!strcmp(a, "-a")) all_frames = 1;
    else if (!strcmp(a, "-D") && v) { dump_frame = atol(v); i++; }
    else if (!strcmp(a, "-O") && v) { dump_path = v; i++; }
    else if (!strcmp(a, "-c") && v) {
      calllog_fp = fopen(v, "w");
      if (calllog_fp == NULL) { perror(v); return 1; }
      i++;
    }
    else usage();
  }
  if (simhome == NULL || script == NULL) usage();
  if ((all_frames || dump_frame >= 0 || dump_path != NULL) &&
      (mps == NULL || (dump_frame >= 0) != (dump_path != NULL) ||
       dump_frame == 0)) usage();
  if (mps != NULL) {
    if (classic) usage();
    sim_home = simhome;
    load_script(mps, simhome, sha);
  }
  if (Startup == 0) {
    fprintf(stderr, "refsim: choose -s, -l or -g (the splash screen is "
            "not supported headless)\n");
    return 1;
  }
  if (Startup > 8 || Startup < -2 || StartupGameLevel < 0 ||
      StartupGameLevel > 2 || every < 1) usage();

  /* main() */
  setenv("SIMHOME", simhome, 1);
  env_init();

  /* tk_main() */
  tk_mainInterp = Tcl_CreateExtendedInterp();
  MainWindow = (Tk_Window)new_fake_tkwin();
  sim_command_init();
  map_command_init();
  editor_command_init();
  graph_command_init();
  date_command_init();
  sprite_command_init();
  Tcl_CreateCommand(tk_mainInterp, "update", cmd_update, NULL, NULL);
  Tcl_CreateCommand(tk_mainInterp, "after", cmd_after, NULL, NULL);
  Tcl_CreateCommand(tk_mainInterp, "headless_new_editor", cmd_new_editor,
                    NULL, NULL);
  Tcl_CreateCommand(tk_mainInterp, "headless_new_map", cmd_new_map,
                    NULL, NULL);
  sim = MakeNewSim();

  sprintf(buf, "source %s", script);
  if (Eval(buf) != TCL_OK) hl_fatal("could not source headless script");

  sim_init();

  sprintf(buf, "UIStartMicropolis {%s} {%s} {%s}",
          HomeDir, ResourceDir, HostName);
  if (Eval(buf) != TCL_OK) hl_fatal("UIStartMicropolis failed");

  if (mps != NULL) {
    /* Tk_MainLoop(), with the script's events at each frame boundary:
       after the frame's timer callback returns, before any idle callback
       it queued. */
    printf("# micropolis-result 1\n");
    printf("# script %s sha256 %s\n", scr.name, sha);
    printf("# runner refsim\n");
    printf("# checksum-format 1\n");
    strcpy(editor_view, "");
    if (Tcl_GlobalEval(tk_mainInterp, "HeadlessEditorView") == TCL_OK) {
      strncat(editor_view, tk_mainInterp->result, sizeof editor_view - 1);
    }
    if (editor_view[0] == '\0' || sim->editor == NULL) {
      hl_fatal("no editor view");
    }
    if (run_header_settings() || run_events(0)) {
      char why[320];
      sprintf(why, "stopped %s", stop_why);
      finish(why);
    } else {
      last_loops = sim_loops;
      for (;;) {
        if (sim_loops >= scr.frames) {
          finish("done");
          break;
        }
        if (!hl_do_one_event()) {
          finish("stopped no-pending-events");
          break;
        }
        if (sim_loops != last_loops) {
          if (sim_loops != last_loops + 1) hl_fatal("frame counter skipped");
          last_loops = sim_loops;
          write_frame();
          if (sim_loops < scr.frames && run_events(sim_loops)) {
            char why[320];
            sprintf(why, "stopped %s", stop_why);
            finish(why);
            break;
          }
        }
      }
    }
    if (calllog_fp != NULL) fclose(calllog_fp);
    return 0;
  }

  /* Tk_MainLoop() */
  printf("# refsim seed=%lu startup=%d level=%d\n", seed_value, Startup,
         StartupGameLevel);
  printf("# frame citytime funds hash\n");
  last_loops = sim_loops;
  while (sim_loops < frames) {
    if (!hl_do_one_event()) {
      printf("# stopped: no pending events (simulation waiting on UI)\n");
      break;
    }
    if (sim_loops != last_loops) {
      last_loops = sim_loops;
      if (sim_loops % every == 0 || sim_loops == frames) {
        printf("%d %ld %ld %08lx\n", sim_loops, (long)CityTime,
               (long)TotalFunds, hl_hash_state());
      }
    }
  }
  if (calllog_fp != NULL) fclose(calllog_fp);
  return 0;
}
