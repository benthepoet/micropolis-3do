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

`ref/patches/headless/headless.tcl` mirrors each procedure an event
runs, with the same `sim` and view commands in the same order (PR #22),
and `refsim -r` runs scripts. `tests/harness/mps.c` is the parser every
runner shares.

The port's platform layer must make the same core calls, including the
`Kick()`, for the same event. Tier 1 compares the results.

## 2. File layout

- Plain ASCII, one statement per line, at most 120 characters. Line ends
  are LF.
- `#` starts a comment that runs to the end of the line. Blank lines are
  ignored.
- Words are separated by one or more spaces. Numbers are decimal, with an
  optional leading `-`, at most 10 digits and at most 2147483647 (the
  seed allows up to 4294967295). Larger values are errors, never
  wrapped, whatever the width of the runner's `long`.
- Names are lower case.
- A file is a **header**, then **events**. The first event line ends the
  header.
- File names: `tests/scripts/<group>/<name>.mps`, with `<name>` at most
  24 characters of `a-z`, `0-9` and `-`. Names are unique across all
  groups, because the result file and the Tier 3 display name a script
  only by `<name>`. The 3DO disc keeps the same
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
| `start city <file>` | Load a bundled city from `cities/` under the runner's `SIMHOME`, as `-l`. A file name, not a path. |
| `start generate <level 1-3>` | Generate a new map at that game level, as `-g -L`. |
| `seed <n>` | Replaces the clock in `RandomlySeedRand` (`ref/patches/README.md`, "Seed seam"). 0 to 4294967295. |
| `frames <n>` | The run ends after frame `n`, or earlier if it stops (section 6). |
| `every <n>` | Optional, default 1. Write a trace line every `n` frames (section 5). The chained checksum covers every frame either way. |
| `priority <0-4>` | The Priority menu's entry (section 4). |
| `speed <0-3>` | `SetSpeedTime` (section 4). |
| `option <name> <0|1>` | One line for each of the eight options `UISetOptions` reports (`micropolis.tcl:2729`): `autobudget`, `autogoto`, `autobulldoze`, `disasters`, `sound`, `animation`, `messages`, `notices`. All eight are required. |
| `answer budget <continue|cancel>` | Optional. Answers every budget that a frame's events leave open (section 4). |

`start` picks one of the three start paths. `refsim -r` runs all three.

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
down. Events with the same frame run in file order. An event's frame must
be less than `frames`: the run ends after frame `frames`, so an event at
or after it would never run, and the parser rejects it.

Between two frames the reference's event loop can also run other timers
(the earthquake timer, the budget timer). Scripts never place an input
between those. An input always lands at the frame boundary: when the
frame's timer callback returns, after the frame's own `sim_update`, and
before any idle callback the frame queued. That is the order Tk 3.x
handles a window event that is already waiting (window events first,
then timers, then idle callbacks).

Each event runs its UI procedure through Tcl's own `Tcl_GlobalEval`, not
the game's logged `Tcl_Eval`, so the event itself is not in the call log.
Every callback it causes is. `refsim -c` writes a comment line for each
event into the call-log file, which is not hashed.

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
| `tax <0-20>` | `SetTaxRate`, the head window's tax slider (`whead.tcl:525`) |
| `budget open` | The menu's Budget entry, `UIShowBudgetAndWait` (`whead.tcl:365`) |
| `fund road <0-100>` | `BudgetSetRoadFund`, one step of the slider |
| `fund fire <0-100>` | `BudgetSetFireFund` |
| `fund police <0-100>` | `BudgetSetPoliceFund` |
| `budget continue` | `BudgetContinue` |
| `budget reset` | `BudgetReset`; the budget stays open |
| `budget cancel` | `BudgetCancel` |

The budget opens from the menu, or by itself once a year when auto-budget
is off or there isn't enough money. The simulation is paused until
`budget continue` or `budget cancel` (`docs/STUB_SPEC.md`, section 3).
There is no 30-second timer.

- `fund` and the three answers need the budget open.
- While it is open, only those, `tax` and `option autobudget` may run.
- Breaking either rule is a script error when the event runs.
- No frame runs while it is open, so the answer carries the frame that
  opened it: the last `F` line of a run without an answer, or one more
  than the number beside `UIShowBudgetAndWait` in the call-log file,
  which counts finished frames.

A standing answer in the header (section 3) closes any budget that the
events at a frame leave open. It runs after them.

### Settings and disasters

| Event | UI procedure |
| --- | --- |
| `priority <0-4>` | The Priority menu's entry (`whead.tcl:313-337`): sets `Priority`, then `SetPriority` |
| `speed <0-3>` | `SetSpeedTime` |
| `pause` | `TogglePause` while running at a non-zero speed: `sim Speed 0` |
| `resume` | `TogglePause` while paused: `sim Speed 3` |
| `option <name> <0|1>` | The option's menu entry: sets its variable, then runs its command (`whead.tcl:220-247`). `autogoto` is the editor's Auto Goto entry, `SetEditorAutoGoto` (`weditor.tcl:134-137`) |
| `disaster <name>` | The disaster menu's "I guess so" answer (`UIDisaster`, `micropolis.tcl:1230`): `fire`, `flood`, `meltdown`, `tornado`, `earthquake`, `monster` |

No menu entry calls `SetSpeedTime`, and the pinned UI has no Speed menu:
its menus change speed only through Priority and Pause, and Pause resumes
at speed 3. Speeds 1 and 2 are reachable only from the game's Tcl
console, which is how TIMEBASE's pace measurements set them
(`spike/guipace/run.sh` types `sim Speed`). `SetSpeedTime` is the UI's
own procedure for it, so scripts use it.

An option is set even if it already has that value, so `option x 1`
when `x` is 1 still runs the command. A checkbutton click would toggle
it instead; the script names the value it wants.

There is no `aircrash`: upstream builds with `-DNO_AIRCRASH`, so
`sim HasAirCrash` is 0 and the menu has no entry (`whead.tcl:281-285`).
The parser rejects it.

Speed 0 and `pause` stop the frame timer (TIMEBASE section 2), so the
frame count stops too. Events at the paused frame still run in file
order, so a `resume` at the same frame restarts it. A script that pauses
and lists any later event without a `resume` or a `start` first is an error.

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

### Another game

| Event | UI procedure |
| --- | --- |
| `start scenario <1-8>` | `UIStartScenario`, as the scenario picker runs it |
| `start city <file>` | `DoLoadCity`, the menu's Load. The file is one of `cities/`, as in the header. |
| `start generate <level 1-3>` | `UIPlayNewCity`, at that game level |

The words are the header's. The new game starts on whatever state the last
one left (`docs/STUB_SPEC.md`, section 5): its options, priority, timers
and random numbers. The header's settings and seed are not applied again,
but the header's standing budget answer goes on working.

- `start` is the only event that may follow a lost scenario.
- A game that starts also ends a pause, because every new game runs at speed 3.
- While the budget is open it is a script error.
- A new game puts the editor in the middle of the map, with the bulldozer,
  as at the first start.
- A script may name at most four different cities in its `start` events.
- A city file that is missing clears the map and starts nothing, as in the
  original. The old game goes on if it was running. If it was paused or lost it
  stays paused, but after a loss other events are then allowed again. The game
  on the 3DO checks the file first.
- `UIPickScenarioMode`, the original's way to its picker, is not run, except
  that the map history is emptied, so that the same game can be asked for
  twice. `ref/patches/headless/headless.tcl` lists what is left out.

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
- `F` lines come every `every` frames, and after the last frame. Each
  shows the state at the end of that frame, before the events listed at
  it, which is what the chain covers.
- The hashes are 8 lower-case hex digits. The state hash covers what
  `tests/STATE_MANIFEST` lists, in canonical big-endian form
  (PORT_PLAN, "State checksum and call log"). The call-log hash covers
  every logged UI call since the start.
- One call of the original's never appears in the log: `UIDidStopPan`,
  made when the camera stops gliding to a message's place. The camera
  belongs to the platform, so the reference doesn't glide, and auto-goto
  never moves the view a script's tools work in (`docs/STUB_SPEC.md`,
  section 7).
- Checksum format 1 is the hash `tests/STATE_MANIFEST` defines. Format 0
  was `refsim`'s provisional M0a hash, which also folded in the call-log
  hash.
- `refsim` writes `# runner refsim` with no build id. A run stopped at
  frame 0 writes no `F` line.
- `chain` starts at 0 and is updated after every frame, written or not.
  The new value is FNV-1a, 32 bits (`hl_hash_bytes`), starting from
  2166136261, over 16 bytes: the old chain, the frame, the state hash
  and the call-log hash, each 32-bit big-endian (`mps_chain`,
  `tests/harness/mps.c`). Tier 3 shows only this number.
- The end reason is `done` (reached `frames`), or `stopped <why>`
  (section 6).

Two results match when every `F` line and the `E` line are equal. The
dump tool reports the first frame that differs.

Golden traces live in `tests/golden/<group>/<name>.result`. Only CI
writes them, from a tagged reference (`tests/golden/CHANGELOG.md`), and
Tier 1 checks on every PR that they are exactly that tag's results.

CI makes them from `main`, so a new or changed script has none until it is
merged. Its PR lists it in `tests/scripts/PENDING`, one `<group>/<name>` a
line. Tier 1 then compares the port with the reference itself on it. The
run that makes the golden traces covers every script and removes the list.
A script with no golden trace that is not on the list fails Tier 1.

The groups:

| Group | What it holds |
| --- | --- |
| `m0c` | The first three, which test the runners |
| `m2` | Short scripts, each for one part of the interface: tools, disasters, options, speeds, the budget, winning, losing |
| `m6` | One game after another: every kind of start, with the last game's timers still waiting, and after losing and winning |
| `long` | The plan's test set: every scenario, every bundled city and 20 generated maps, for 50 years. On the 3DO they run weekly and at milestones (`.github/workflows/long.yml`), not on every PR |

`checksum-format` changes whenever the hashed state, its order or the hash
function changes. Golden traces record it, and CI regenerates them when it
changes (`tests/golden/CHANGELOG.md`).

## 6. Stopping

A run stops early, and writes `E ... stopped <why>`, when:

- the simulation waits on UI that the script has no answer for (the
  budget, or a lost scenario, which only another game can follow), or is
  paused with no events left: `stopped no-pending-events`;
- an event is invalid at the point it runs (a tool outside the view, an
  event after a pause with no `resume`, a budget event with no budget
  open, anything but another game after losing): `stopped script-error line N: why`;
- the 3DO build catches an assert or a crash. It also shows the script,
  frame and failing check on screen (PORT_PLAN, "Crash display").

A stop is a result like any other: it matches only if the reference
stopped at the same frame for the same reason.

## 7. Settled by the stub spec

`docs/STUB_SPEC.md` settles what this section used to list:

- `Kick()` and its single queued `sim_update()`: section 2.
- The end of a scenario and the period after it: section 4.
- What the port logs for `UIStartMicropolis`: section 10. Every reference
  run uses `-H ref/micropolis-activity` from the root of its tree
  (`crosscheck.sh`, `tests/harness/golden.sh`).

Still open: `save` and `load` (M8).
