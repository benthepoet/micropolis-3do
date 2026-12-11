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
    "  -c file     write the UI call log to file\n");
  exit(1);
}

int main(int argc, char **argv)
{
  char *simhome = NULL, *script = NULL;
  long frames = 100, every = 1;
  int last_loops;
  int i;
  char buf[1024];

  for (i = 1; i < argc; i++) {
    char *a = argv[i];
    char *v = (i + 1 < argc) ? argv[i + 1] : NULL;
    if (!strcmp(a, "-H") && v) { simhome = v; i++; }
    else if (!strcmp(a, "-T") && v) { script = v; i++; }
    else if (!strcmp(a, "-s") && v) { Startup = atoi(v); i++; }
    else if (!strcmp(a, "-l") && v) { Startup = -2; StartupName = v; i++; }
    else if (!strcmp(a, "-g")) { Startup = -1; }
    else if (!strcmp(a, "-L") && v) { StartupGameLevel = atoi(v) - 1; i++; }
    else if (!strcmp(a, "-S") && v) { seed_value = strtoul(v, NULL, 0); i++; }
    else if (!strcmp(a, "-f") && v) { frames = atol(v); i++; }
    else if (!strcmp(a, "-e") && v) { every = atol(v); i++; }
    else if (!strcmp(a, "-c") && v) {
      calllog_fp = fopen(v, "w");
      if (calllog_fp == NULL) { perror(v); return 1; }
      i++;
    }
    else usage();
  }
  if (simhome == NULL || script == NULL) usage();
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
