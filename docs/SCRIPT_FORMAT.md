# Test script format

Version 1, proposed in M0c. A test script fixes a starting state and lists
the inputs a run receives, frame by frame. The same script file runs on:

- the headless reference (`refsim`), which writes the golden trace;
- the ported core on the PC (Tier 1);
- the 3DO build in Opera (Tier 2) and on the FZ-1 (Tier 3), which load it
  from the disc.

Scripts live in `tests/scripts/`, a protected path. This document defines
the format and the result file. It does not change any reference
behaviour: where the reference must choose how a UI answer is given (the
budget dialog, the end of a scenario), `docs/STUB_SPEC.md` decides, and
this format only carries the answer.

Line numbers are in `ref/micropolis-activity/`.

## 1. Why inputs are UI events

A script input replays a **UI procedure** of `res/micropolis.tcl`, not a
bare `sim` command. The UI procedures do simulation work of their own, and
a script that skipped them would test a game nobody played:

- `EditorToolDown`, `EditorToolDrag` and `EditorToolUp`
  (`micropolis.tcl:2508-2556`) each run `sim NeedRest 5`, which changes
  frame timing (TIMEBASE section 2). `EditorToolUp` also runs
  `sim UpdateMaps` and `sim UpdateEditors`.
- The monster disaster (`UIMakeMonster`, `micropolis.tcl:4933-4935`, from
  the menu at `whead.tcl:270-271`) picks its spot with
  `sim Rand 120` and `sim Rand 100`, so it draws from the simulation's
  random-number generator in Tcl.
- `SetPriority` (`micropolis.tcl:2677-2700`) sets `sim Delay` and
  `sim Skips` together.
- Every editor command (`Pan`, `ToolDown`, `ToolDrag`, `ToolUp`,
  `w_editor.c:195-344`) ends with `Kick()` (`w_tk.c:680-686`). That queues
  an idle `DelayedUpdate`, which sets `sim_skip = 0` and runs
  `sim_update()` (`w_tk.c:671-677`): editor updates, tile animation, the
  earthquake's `Rand` calls and the date and message updates
  (TIMEBASE section 1). So even a pan can change the simulation.

**The reference does not mirror these procedures yet.** Today
`ref/patches/headless/headless.tcl` mirrors only the procedures that call
back into `sim` on the supported start paths. Of the procedures this
document names, only `SetPriority` is there. Each other event in sections
3 and 4 needs its procedure added to `headless.tcl`, with the same `sim`
calls in the same order. That is a reference PR, and until it lands no
golden trace can contain those events (section 7).

The port's platform layer must make the same core calls, including the
`Kick()`, for the same event. Tier 1 compares the results.

## 2. File layout

- Plain ASCII, one statement per line, at most 120 characters. Line ends
  are LF.
- `#` starts a comment that runs to the end of the line. Blank lines are
  ignored.
- Words are separated by one or more spaces. Numbers are decimal, with an
  optional leading `-`.
- Names are lower case.
- A file is a **header**, then **events**. The first event line ends the
  header.
- File names: `tests/scripts/<group>/<name>.mps`, with `<name>` at most
  24 characters of `a-z`, `0-9` and `-`. The 3DO disc keeps the same
  relative paths under `scripts/`.

Any line the parser does not understand is an error that stops the run.
Nothing is ignored or defaulted silently.

## 3. Header

Every header line is required unless marked optional, and each appears
once. Their order is free.

| Line | Meaning |
| --- | --- |
| `micropolis-script 1` | Format version. Must be the first line that is not a comment. |
| `name <name>` | Must equal the file name without `.mps`. |
| `start scenario <1-8>` | Start the scenario, as `-s`. |
| `start city <file>` | Load a bundled city from `cities/`, as `-l`. |
| `start generate <level 1-3>` | Generate a new map at that game level, as `-g -L`. |
| `seed <n>` | Replaces the clock in `RandomlySeedRand` (`ref/patches/README.md`, "Seed seam"). 0 to 4294967295. |
| `frames <n>` | The run ends after frame `n`, or earlier if it stops (section 6). |
| `every <n>` | Optional, default 1. Write a trace line every `n` frames (section 5). The chained checksum covers every frame either way. |
| `priority <0-4>` | `SetPriority`. |
| `speed <0-3>` | `SetSpeedTime`. |
| `option <name> <0|1>` | One line for each of the eight options `UISetOptions` reports (`micropolis.tcl:2729`): `autobudget`, `autogoto`, `autobulldoze`, `disasters`, `sound`, `animation`, `messages`, `notices`. All eight are required. |

`start` picks one of the three start paths. `refsim` already supports all
three.

The header's settings are applied after startup and before frame 1, in
this order: `priority`, `speed`, then the options in the order listed
above. Each one goes through its UI procedure even if the value is
already set, so the call log always starts the same way. They count as
events at frame 0 (section 4) that run before any event the script lists
at `@0`.

## 4. Events

```
@<frame> <event> <arguments...>
```

`@<frame>` is the number of frames completed when the event runs. `@0` is
after startup and the header settings, before frame 1. `@120` runs after
frame 120 completes and before frame 121 starts. Frame numbers never go
down. Events with the same frame run in file order.

Between two frames the reference's event loop can also run other timers
(the earthquake timer, the budget timer). Scripts never place an input
between those. An input always lands at the frame boundary, after the
frame's own `sim_update` and before the next frame timer fires.

### Tools

| Event | UI procedure |
| --- | --- |
| `tool <name>` | `EditorSetTool` on the editor view |
| `pan <x> <y>` | `PanView` on the editor view: centre it on world pixel `x`, `y` |
| `down <x> <y>` | `EditorToolDown none` |
| `cdown <x> <y>` | `EditorToolDown constrain` (Control-click) |
| `drag <x> <y>` | `EditorToolDrag` |
| `up <x> <y>` | `EditorToolUp` |

Tool names, in `ToolState` order: `res`, `com`, `ind`, `fire`, `query`,
`police`, `wire`, `dozer`, `rail`, `road`, `chalk`, `eraser`, `stadium`,
`park`, `seaport`, `coal`, `nuclear`, `airport`. They are states 0 to 17
(`src/sim/headers/sim.h:429-446`). State 18, `networkState`, has no
button in the UI, so scripts can't select it.

Coordinates are **world pixels**: tile `t` covers pixels `16t` to
`16t+15`. Scripts use the tile centre, `16t+8`, unless a test needs
another pixel (the chalk tool draws at pixel level).

The GUI gives tools view coordinates, and `ViewToPixelCoords`
(`src/sim/w_x.c:123-140`) turns them into world pixels. It also clamps
them to the tiles the view shows. The reference's editor view is clamped
to 256x256 pixels (`ref/patches/README.md`, "Display views"), so it shows
16x16 tiles. A script therefore pans the view before it works outside the
visible area, as a player would scroll:

- `pan` runs `PanView` (`micropolis.tcl:4191-4194`), which the UI uses
  to centre a view: `FollowView` with no sprite, then the editor's `Pan`
  command (`DoPanTo`, `w_editor.c:195-209`).
- A `down`, `cdown`, `drag` or `up` outside the current view is a script
  error. It is never clamped, so a script can't depend on clamping by
  accident.

The 3DO view is a different size, and its input layer turns these world
coordinates into the same core calls. On the 3DO, `pan` does not move
the 3DO's own view, but it must still make the `Kick()` that the
reference's `Pan` command makes. Which core or platform-API call that is,
and how the port queues it, is for `docs/FUNCTION_MAP.md` and
`docs/STUB_SPEC.md` to define (section 7).

### Budget and taxes

| Event | UI procedure |
| --- | --- |
| `tax <0-20>` | `SetTaxRate` |
| `fund road <0-100>` | `BudgetSetRoadFund` |
| `fund fire <0-100>` | `BudgetSetFireFund` |
| `fund police <0-100>` | `BudgetSetPoliceFund` |
| `budget continue` | `BudgetContinue` |
| `budget reset` | `BudgetReset` |
| `budget cancel` | `BudgetCancel` |

`budget` answers the budget dialog. When and how the dialog opens and
waits headless is the stub spec's choice (`UIShowBudgetAndWait`, and its
budget timer `micropolis.tcl:1606-1676`, which runs on real time). Until
`docs/STUB_SPEC.md` decides it, `budget` events are reserved and a
script that reaches the dialog stops (section 6).

### Settings and disasters

| Event | UI procedure |
| --- | --- |
| `priority <0-4>` | `SetPriority` |
| `speed <0-3>` | `SetSpeedTime` |
| `pause` | `TogglePause` while running at a non-zero speed: `sim Speed 0` |
| `resume` | `TogglePause` while paused: `sim Speed 3` |
| `option <name> <0|1>` | The option's menu command (`whead.tcl:223-247`) |
| `disaster <name>` | The disaster menu's "I guess so" answer (`UIDisaster`, `micropolis.tcl:1230`): `fire`, `flood`, `meltdown`, `aircrash`, `tornado`, `earthquake`, `monster` |

Speed 0 and `pause` stop the frame timer (TIMEBASE section 2), so the
frame count stops too. Events at the paused frame still run in file
order, so a `resume` at the same frame restarts it. A script that pauses
and lists any later event without a `resume` first is an error.

`resume` does not restore the speed in force before `pause`:
`TogglePause` (`micropolis.tcl:4957-4968`) always resumes at speed 3. A
script that wants another speed lists a `speed` event after `resume`.
`TogglePause` also tests the UI's `State` variable. Its test is
`State != play || [sim Speed]` (`micropolis.tcl:4960`), so when `State` is
not `play` it always pauses. The headless reference has to set `State` as
`UIPlayGame` does, so that `pause` and `resume` behave as in a game. A
`pause` while already paused, or a `resume` while running, is a script
error. `TogglePause` ends with `MakeRunningSound`, which only plays a
sound. The mirror keeps the call, as it keeps every UI call.

### Saves

`save <slot>` and `load <slot>` are reserved for M8.

## 5. Result file

Every run writes one result file. The golden trace is the reference's
result file for the same script.

```
# micropolis-result 1
# script <name> sha256 <hex of the script file>
# runner <refsim|pc|3do> <build id>
# checksum-format <n>
F <frame> <citytime> <funds> <state hash> <call-log hash>
...
E <frames run> <chain> <end reason>
```

- Lines starting with `#` are information. A comparison ignores them
  except `script` and `checksum-format`, which must match.
- `F` lines come every `every` frames, and after the last frame.
- The hashes are 8 lower-case hex digits. The state hash covers what
  `tests/STATE_MANIFEST` lists, in canonical big-endian form
  (PORT_PLAN, "State checksum and call log"). The call-log hash covers
  every logged UI call since the start.
- `chain` starts at 0 and is updated after every frame, written or not:
  `chain = hash(chain, frame, state hash, call-log hash)`, each field as
  32-bit big-endian. Tier 3 shows only this number.
- The end reason is `done` (reached `frames`), or `stopped <why>`
  (section 6).

Two results match when every `F` line and the `E` line are equal. The
dump tool reports the first frame that differs.

`checksum-format` changes whenever the hashed state, its order or the hash
function changes. Golden traces record it, and CI regenerates them when it
changes (`tests/golden/CHANGELOG.md`).

## 6. Stopping

A run stops early, and writes `E ... stopped <why>`, when:

- the simulation waits on UI that the script has no answer for (`refsim`
  prints `# stopped: no pending events` today);
- an event is invalid at the point it runs (a tool outside the view, an
  event after a pause with no `resume`);
- the 3DO build catches an assert or a crash. It also shows the script,
  frame and failing check on screen (PORT_PLAN, "Crash display").

A stop is a result like any other: it matches only if the reference
stopped at the same frame for the same reason.

## 7. What is still open

- **[reference PR]** Mirror in `headless.tcl` every procedure that sections
  3 and 4 use, except `SetPriority`, which is already there:
  - `EditorSetTool`, `EditorToolDown`, `EditorToolDrag`,
    `EditorToolUp`, `PanView`;
  - `SetTaxRate`, `BudgetSetRoadFund`, `BudgetSetFireFund`,
    `BudgetSetPoliceFund`;
  - `SetSpeedTime`, `TogglePause`;
  - the option menu commands;
  - the disaster commands, including `UIMakeMonster`.

  Then teach `refsim` to read a script.
- **[FUNCTION_MAP, STUB_SPEC]** The port's seam for `Kick()` and its idle
  `sim_update()`, which `pan` and every tool event need. `Kick()` queues
  at most one update (`UpdateDelayed`, `w_tk.c:680-686`). So several tool
  or pan events at one frame boundary make a single `sim_update()`, and
  the port must do the same.

- **[STUB_SPEC]** The budget dialog's answers, the end of a scenario, and
  the period after it.
- **[STATE_MANIFEST]** The state hash. Until it lands, `refsim`'s
  provisional M0a hash is checksum format 0.
- The hash function for `chain`. The proposal is the hash `refsim`
  already uses for the call log (`hl_hash_bytes`), so the 3DO needs one
  hash routine.
