# Reference patch layer

The headless reference is the pinned upstream source
(`ref/micropolis-activity/`, see `ref/UPSTREAM.md`) built **unmodified**,
plus the files in this directory. Nothing in `ref/micropolis-activity/` is
edited, and no upstream line is patched.

Everything that differs from the shipped X11 game is listed here. Review
this list, not a diff of upstream.

## How it is built

`ref/build/Makefile` compiles:

- every file in upstream's `src/sim/makefile` `SRCS` list, with upstream's
  defines (`-DIS_LINUX -DNO_AIRCRASH`);
- the bundled Tcl 6.4 (`src/tcl/`, upstream's `libtcl.a` object list), so
  the game's `sim` commands and `Eval()` callbacks run through a real Tcl
  interpreter;
- `headless/*.c` from this directory.

The flags are the pinned ones: `-m32 -msse2 -mfpmath=sse -std=gnu89
-fwrapv -fno-strict-aliasing -ffp-contract=off`, at `-O0` for the
reference. Tk, X11, Xpm and XShm are not linked.

## Build-level changes to upstream objects

| Change | Where | Why |
| --- | --- | --- |
| `-Dmain=upstream_main` | `sim.c` | The driver owns startup. Upstream `main()` is still compiled, just never called. |
| `objcopy --redefine-sym next=ref_rand_next --globalize-symbol=...` | `rand.o` | Exposes the generator's `static next` to the state hash. No code changes. |
| `objcopy --redefine-sym Tcl_Eval=TclRealEval` | Tcl objects | Calls inside Tcl go straight to the evaluator. Only the game's calls reach the logging `Tcl_Eval`. |
| `-Wl,--wrap=gettimeofday` | link | Every clock read returns the virtual clock. |
| `-Wl,--wrap=RandomlySeedRand` | link | Seed seam: see below. |
| `-fno-toplevel-reorder` | gcc builds above `-O0` only | Keeps globals in source order, as gcc `-O0` and clang do. BUG-001 reads past an array, so the layout changes behaviour. Cross-check builds only; the reference is gcc `-O0`. |
| `-Wno-return-type` | clang builds only | clang treats upstream's `return;` in implicit-int functions as an error even under `-w`. Diagnostic only. |

## Headless files

| File | Replaces | Behaviour the simulation can observe |
| --- | --- | --- |
| `headless/driver.c` | `main()`, `tk_main()`, `Tk_MainLoop()` | Startup in upstream's order. One editor view and one map view (see "Display views"). The seed seam. Frame loop and trace output. |
| `headless/tk_events.c` | Tk event loop, timers, idle callbacks, `Tk_GetUid`; `Tcl_Eval` | Virtual clock. Timers fire in deadline order, and idle callbacks run as in Tk 3.x. Every game `Tcl_Eval` is logged and hashed. |
| `headless/toolkit_stubs.c` | 95 Tk/X11/Xpm/XShm functions | None. Each returns 0 and only draws or manages windows. |
| `headless/headless.tcl` | `res/micropolis.tcl`, and the window scripts `res/weditor.tcl` and `res/wmap.tcl` | Mirrors every UI proc on the supported start paths that calls back into `sim` or a view, with the same calls in the same order, and `UISetGameLevel`, which keeps the level that a new city starts at. Everything else falls through to `unknown` and does nothing. |
| `headless/statehash.c` | (new) | The state hash, checksum format 1, and the state dump. `tests/STATE_MANIFEST` defines both. |
| `headless/statelist.h` | (new) | The manifest as C macro calls, written by `tools/fmap/manifest.py list`. Tier 1 checks that it is current. |
| `tests/harness/mps.c` (outside this directory) | (new) | None. Parses test scripts; the result file's chain and SHA-256. |

### Seed seam

Upstream `RandomlySeedRand()` (`s_sim.c`) runs
`SeedRand(time.tv_usec ^ time.tv_sec ^ sim_rand())`. It is called by
`InitWillStuff()` on every city load, scenario start and new map, and at
the end of `GenerateMap()`. The wrapper runs `SeedRand(seed ^ sim_rand())`:
only the clock is replaced, and the `sim_rand()` step is kept.

### Virtual clock

The clock starts at a fixed epoch and moves only when the event loop jumps
to the next timer. Code takes zero virtual time. The original's frame
timer (`MicropolisTimerProc`, with `sim_delay` and the 50 ms minimum
while `NeedRest` or `ShakeNow` is set) and the earthquake timer
(`earthquake_delay`, 3000 ms) run on this clock. In the X11 game the
time between frames also includes the frame's own run time, so the number
of frames an earthquake lasts was never deterministic. The stub spec has
to fix it. With the virtual clock, frames are 50 ms apart while shaking,
so a quake lasts 60 frames, and 50 ms apart while `NeedRest` counts down.

The 50 ms rest is applied inside `ReallyStartMicropolisTimer`'s loop over
`XDisplays` (`w_tk.c:603-617`). Upstream's `FindXDisplay` adds each
display to that list (`w_x.c:482`); the driver's fake display is added
the same way, with an empty Tk display (no mouse button held, no grab).
Until PR #11 it was not, so the reference never rested:
every frame was `sim_delay` apart and quakes lasted 120 frames.

On the `-s`/`-l`/`-g` start paths the first frame timer is armed in
`UIStartMicropolis`'s `update`, before `AddPlayer` creates the views,
the same order as upstream (`micropolis.tcl:4733-4741`). The display
list is still empty then, so frame 1 comes 25 ms after the start, and
frames 2 to 10 are 50 ms apart (`NeedRest` 9 down to 1).

### Display views

The pinned source runs simulation code from display code:

- `DoUpdateEditor` (`w_editor.c:906-909`) and `DoUpdateMap`
  (`w_map.c:397-400`) call `Rand(16)` twice per `ShakeNow` level, for
  every visible view, every time it updates during an earthquake.
- Tile animation (`animateTiles`) runs only from `DoUpdateEditor`, when a
  visible editor updates.
- `ditherMap` (`g_map.c:294`) calls `Rand16()` on monochrome displays.
  The colormap setup in `w_x.c:317` calls it when colours can't be
  allocated.

`g_cam.c` also calls `Rand16()`, but only in the camera code, which
needs `-DCAM`. Upstream's Linux build leaves CAM off, so it never runs.

So the reference fixes the display: one colour display with one editor
view and one map view, both visible, never skipping. That's the default
single-player layout. The views carry `InitNewView`'s defaults (AutoGoto 0,
as `weditor.tcl:521` sets) and its initial geometry: the editor is
clamped to 256x256 and the pan is centred. `DoResizeView`'s size fields
are set as it sets them, because it needs X pixmaps, and its last editor
steps, `AllocTiles` and `DoAdjustPan`, run as written. The view type is
`-1`, so no pixels are drawn and every other line of `DoUpdateEditor` and
`DoUpdateMap` runs as written. The fake display is on `XDisplays`, as
upstream's displays are (see "Virtual clock").

#### Window setup

Upstream creates each view with the `editorview` or `mapview` widget
command (`TileViewCmd`, `w_tk.c:127-220`), inside the window scripts
`res/weditor.tcl` and `res/wmap.tcl`. The headless stand-ins
`headless_new_editor path` and `headless_new_map path` (`driver.c`) take
the same steps in the same order. They register `path` as the view's
widget command (`DoEditorCmd`, `DoMapCmd`), give the fake window that path
name, call `DoNewEditor` or `DoNewMap` and `EventuallyRedrawView`, and,
for the map, run `DoUpdateMap` once. The view is still invisible then, as
`InitNewView` leaves it (`w_x.c:530`), so that `DoUpdateMap` only counts
the update and returns. Upstream makes a view visible when Tk maps its
window (the `<Map>` binding, `weditor.tcl:89`, `wmap.tcl:81`). The
reference has no window system, so each stand-in makes its view visible
as its last step. That is earlier than upstream, where the window is
mapped in the script's `update idletasks`, after `InitEditor` and
`InitMap`. Today nothing between the two reads `visible`: only
`DoUpdateEditor` and `DoUpdateMap` test it, and nothing calls them there.
A later mirror that does must move this step. The widget options the scripts pass (`-font`) are not
taken: they only set the window's font and size request.

`headless.tcl` mirrors the rest of both window scripts as
`MakeWindow.editor` and `MakeWindow.map`, keeping every line that reaches
`sim` or a view, in order. Window paths are built as upstream builds them
(`Unique`, `LinkWindow`), so the head is `.head0`, the editor view is
`.head0.col2.editor1.centerframe.view` and the map view is
`.head0.col1.w2.map2.centerframe.view`. The lines that matter to the
simulation:

- `InitEditor` (`micropolis.tcl:2452-2461`): `$e ToolState 7` runs
  `setWandState`, which calls `DoUpdateHeads()` and the `UISetToolState`
  callback. `$e Pan 960 800` centres the editor on the map and calls
  `Kick()`.
- `InitMap`: `$m MapState 0` calls the `UISetMapState` callback and
  `Kick()`.

`Kick()` queues one idle `sim_update()` (`w_tk.c:671-686`). It runs in the
window scripts' `update idletasks`, before frame 1, and animates the tiles
once, as upstream does on every start. Before this was mirrored (until PR
#21), the reference skipped that update: every trace started one
animation step behind upstream, and the call log lacked the two
callbacks.

The fake windows are never mapped, so the `DisplayTileView` that
`EventuallyRedrawView` queues does nothing (`w_tk.c:309`). In the X11
game, window exposures also redraw views, and those redraws can animate
tiles. That timing depends on the window system and was never
deterministic. The stub spec has to fix it; the reference has no
exposures.

#### New game and the monster's roar

`InitWillStuff` runs at startup and on every load, scenario and new city.
It calls `DoNewGame`, which evaluates `UINewGame` (`micropolis.tcl:5201`).
That runs `sim InitGame`, `InitEditors`, `InitMaps`, `update` and
`sim UpdateMaps`. The mirror keeps all of it except `InitGraphs`: there
are no graph windows.

`MakeSound("city", "Monster -speed [MonsterSpeed]")` (`s_msg.c:343`,
`w_sprite.c:1005`) makes Tcl evaluate `MonsterSpeed`
(`micropolis.tcl:1027`), which calls `sim Rand 40`. With sound on, each
roar therefore steps the simulation's generator.

Before these were mirrored, both fell through to `unknown`. The call log
lacked the calls `UINewGame` causes, so every trace's hash differed from
frame 1, though no other hashed value did in the three M0c scripts. With
sound on, a roar left the generator one step behind upstream. Results
made from the `ref-1` tag have both gaps.

### Test scripts

`refsim -r file.mps` runs a test script (`docs/SCRIPT_FORMAT.md`) and
writes its result file to stdout. The parser, chain and SHA-256 are in
`tests/harness/mps.c`, shared with the port's runners.

- **Timing.** Header settings, then `@0` events, run after
  `UIStartMicropolis`. Each later `@N` runs when frame N's timer callback
  returns, before any idle callback the frame queued.
- **How an event runs.** The driver builds the UI procedure call and runs
  it with `Tcl_GlobalEval`, Tcl's own entry point. It isn't a game
  `Tcl_Eval`, so it isn't logged; the callbacks it causes are.
- **Procedures.** `headless.tcl` mirrors every procedure an event runs:
  - `EditorSetTool`, `PanView` with `FollowView`, `EditorToolDown`,
    `EditorToolDrag`, `EditorToolUp` with `EditorTool`, `StartChalk` and
    `StopChalk`;
  - `SetTaxRate`, `SetSpeedTime`, `TogglePause` with `MakeRunningSound`,
    and `UIMakeMonster`;
  - `UIStartScenario`, `DoLoadCity` and `UIPlayNewCity`, for another game.
    `HeadlessStart` empties the map history first (`InitHistory`).
  
  Three `Headless*` procedures stand for menu entries: a Tk checkbutton
  or radiobutton sets its variable, then runs its command.
- **Tcl and Tk built-ins.** `min` (TclX) and `winfo toplevel` (Tk) are
  provided in Tcl, because upstream's procedures use them. A view's
  toplevel is its head window.
- **Coordinates.** World pixels become editor-view coordinates by the
  inverse of `ViewToPixelCoords`. A point outside the view's tiles stops
  the run instead of being clamped.

- **Dumps.** `-a` writes an `F` line every frame, and `-D N -O file`
  writes the state at the end of frame N. `statehash.c`'s `hl_dump_state`
  walks the same list as the hash and also writes each value by name, so
  a dump holds exactly what the hash covers (`tests/harness/README.md`).
  Naming each value doesn't change the hash.

`ref/build/crosscheck.sh` runs every `tests/scripts/**/*.mps` on the four
builds and checks runtime script errors. `spike/armrefsim/compare.sh`
runs them under Norcroft in the ARMulator.

### Waiting on the UI

The simulation pauses for the UI in two places. `docs/STUB_SPEC.md` says
what happens in each:
- **The budget dialog** (`UIShowBudgetAndWait`). A script answers it with
  `budget` events or the header's `answer budget` line. Runs without a
  script (`-s`, `-l`, `-g`) have no answer.
- **Losing a scenario** (`UILoseGame`). There is no answer. Only a `start`
  event, another game, may follow; any other is a script error.

With no answer the driver stops: `stopped no-pending-events` in a result
file, `# stopped: no pending events` without a script.

The splash screen (a start without `-s`, `-l` or `-g`) is not supported.
The port replaces it.
