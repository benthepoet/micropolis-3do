# Timebase

What a frame is, what runs in it, how frames are spaced in time, and how
fast the original runs. PORT_PLAN ("Timebase") makes the frame the trace
unit; this document replaces its "[verify in M0]" sketch with what the
pinned source does. Line numbers are in `ref/micropolis-activity/`.

Sources: the pinned source; the headless reference
(`ref/patches/headless/`, whose virtual clock is described in
`ref/patches/README.md`); and the GUI game measured in M0a
(`spike/guipace/`, PR #9).

## 1. A frame

A frame is one call of `sim_loop(1)` (`src/sim/sim.c:560-589`). The Tk
timer `MicropolisTimerProc` (`w_tk.c:579-594`) calls it while
`SimSpeed != 0` and then re-arms itself. In order:

1. `SimFrame()` (`s_sim.c:90-109`). It returns at once when
   `SimSpeed == 0`. Otherwise it increments `Spdcycle` (wrapping 1023 to
   0). At speed 1 it returns unless `Spdcycle % 5 == 0`; at speed 2,
   unless `Spdcycle % 3 == 0`. Then it increments `Fcycle` (same wrap)
   and calls `Simulate(Fcycle & 15)`. That call is a **sim step**.
2. `MoveObjects()` (`w_sprite.c:614`): every sprite, every frame,
   including frames whose sim step was skipped.
3. `sim_loops++`. This is the frame counter.
4. `sim_update()` (`sim.c:249-266`), every frame:
   - `flagBlink` is set from the clock's microseconds (section 3);
   - `TilesAnimated = 0`, only `if (SimSpeed && !heat_steps)`
     (`sim.c:254-256`);
   - `sim_update_editors()`: each editor view's `DoUpdateEditor`, then
     `DoUpdateHeads()`, which runs `updateDate()` and so `doMessage()`
     (`w_update.c:150-190`). `DoUpdateEditor` returns early for an
     invisible view, and, unless the screen is shaking, on frames that
     `sim_skips` or the view's own `skips` skip (`w_editor.c:844-864`).
     Otherwise it runs `animateTiles()` if `DoAnimation && SimSpeed &&
     !heat_steps && !TilesAnimated`, and sets `TilesAnimated = 1`
     (`w_editor.c:872-875`). So tiles animate **once per frame**, in the
     first editor view that gets that far, however many views there
     are;
   - `sim_update_maps()`, `sim_update_graphs()`;
   - `sim_update_budgets()` and `sim_update_evaluations()`, skipped
     while `sim_skips != 0 && sim_skip != 0`;
   - `UpdateFlush()`, which counts `sim_skip` down (`w_x.c:151-161`).

Steps 1 and 2 are the simulation proper. Step 4 is display code that
also writes simulation state: `NewMapFlags`, `NewMap`, `CensusChanged`,
`EvalChanged`, `NewGraph`, `TilesAnimated`, `flagBlink`, `MesNum`,
`LastMesTime`, the date wrap in `updateDate`, and, while the screen
shakes, the random-number stream: every visible editor *and* map
view that updates makes `2 x ShakeNow` `Rand(16)` calls
(`w_editor.c:906-909`, outside its `view->invalid` test;
`w_map.c:397-400`, inside a test that `ShakeNow` makes true). See
`M0A_REFERENCE.md`, "Findings for M0b". The port runs all of step 4's state effects every frame, in this
order, whether or not anything is drawn.

`heat_steps` (`sim.c:565-576`) replaces steps 1 and 2 with the
cellular-automaton toy behind `sim HeatSteps`. No menu reaches it. The
port leaves it out, and the scripts never set it.

### The 16 phases

A sim step runs one phase, `Fcycle & 15` (`s_sim.c:125-203`). `Scycle`
counts phase-0 steps. `x` is `SimSpeed` capped at 3.

| Phase | Work |
| --- | --- |
| 0 | `Scycle++`; the initial evaluation if pending; **`CityTime++`**; `AvCityTax += CityTax`; `SetValves()` on even `Scycle`; `ClearCensus()` |
| 1-8 | `MapScan` of one eighth of the map's columns each |
| 9 | Census every `CENSUSRATE` ticks, long census every 12 of those; tax collection and `CityEvaluation()` every `TAXFREQ` ticks |
| 10 | `DecROGMem()` every 5th `Scycle`; `DecTrafficMem()`; map flags; `SendMessages()` |
| 11 | `DoPowerScan()` when `Scycle % SpdPwr[x] == 0` (1, 2, 4, 5) |
| 12 | `PTLScan()` when `Scycle % SpdPtl[x] == 0` (1, 2, 7, 17) |
| 13 | `CrimeScan()` when `Scycle % SpdCri[x] == 0` (1, 1, 8, 18) |
| 14 | `PopDenScan()` when `Scycle % SpdPop[x] == 0` (1, 1, 9, 19) |
| 15 | `FireAnalysis()` when `Scycle % SpdFir[x] == 0` (1, 1, 10, 20); `DoDisasters()` |

So 16 steps make one `CityTime` tick, 4 ticks a month and 48 a year
(768 steps). The heavy scans in phases 11-15 run less often at higher
speeds, counted in `Scycle`, so their cost per step depends on the
speed setting. The FZ-1 speed test times each phase separately for this
reason (`spike/fz1speed/`, PR #8).

### Hashed counters

`sim_loops`, `Spdcycle`, `Fcycle`, `Scycle`, `CityTime`, `sim_skip`,
`sim_skips` and `sim_delay` are in the provisional state hash
(`ref/patches/headless/statehash.c`), and M0b's `tests/STATE_MANIFEST`
must keep them. The checksum is taken after every frame, after step 4.

## 2. When frames happen

`MicropolisTimerProc` runs a frame, then `StartMicropolisTimer` queues
`ReallyStartMicropolisTimer` as an idle callback, which arms a Tk timer
`delay` microseconds ahead (`w_tk.c:598-635`):

- `delay = sim_delay`, set by the Priority menu through `SetPriority`
  (`res/micropolis.tcl:2677-2700`):

  | Priority | `sim_delay` | `sim_skips` |
  | --- | --- | --- |
  | 0 | 500,000 us | 0 |
  | 1 | 100,000 us | 0 |
  | 2 (default, `micropolis.tcl:98`) | 25,000 us | 0 |
  | 3 | 5,000 us | 20 |
  | 4 | 5 us | 500 |

- `delay` is raised to at least 50,000 us while `NeedRest > 0` or
  `ShakeNow != 0`. The same test also looks at a pressed mouse button or
  a Tk grab, but that branch is empty (`w_tk.c:606-614`), so input does
  not change the spacing.
  `MicropolisTimerProc` decrements `NeedRest` once per firing.
  Two things set it, both from Tcl:
  - `UIPlayGame` sets `sim NeedRest 10` (`micropolis.tcl:5094`), so the
    first 10 frames after play starts are at least 50 ms apart.
  - Every editor tool event sets `sim NeedRest 5`: `EditorToolDown`,
    `EditorToolDrag` and `EditorToolUp` (`micropolis.tcl:2530, 2536,
    2557`). So each tool press, each drag step and each release makes
    the next 5 frames at least 50 ms apart. Through the virtual clock
    (section 3) that changes `flagBlink` and `TickCount()`, so a
    scripted tool call must set `NeedRest` to 5 as the original's
    handler does; STUB_SPEC records it with the tool seam.
- `SimSpeed == 0` (paused, or speed set to 0) stops the timer. No frames
  run, so `sim_loops` stops too. The budget dialog (`UIShowBudgetAndWait`
  calls `sim Pause`) and the lose-game dialog stop frames until they are
  answered.

The speed setting does not change how often frames run, only how many
frames carry a sim step (section 1). Sprites, animation, the date and
messages advance every frame at every speed.

## 3. Time inside the simulation

The pinned source reads the wall clock in places that change simulation
state. The headless reference replaces the clock with a virtual one
(`ref/patches/README.md`, "Virtual clock"): it starts at a fixed epoch
(1,000,000,000 s), code takes no time, and the clock jumps to each timer
as it fires. So frame `n+1` is exactly `delay` after frame `n`. The port
runs the same virtual clock, driven by frames, never by the 3DO's
timer.

| Clock use | Where | State it changes | Under the virtual clock |
| --- | --- | --- | --- |
| Frame timer | `w_tk.c:598-635` | When frames run | `delay` apart (section 2) |
| `flagBlink` | `sim.c:251-253` | `flagBlink`: +1 in the first half of each second, -1 in the second | From the virtual microseconds |
| `TickCount()` | `w_stubs.c:100-106`, used by `doMessage` (`s_msg.c:308-318`) | `LastMesTime`, and `MesNum` when the timeout (meant as 30 s) fires | Overflows; see BUG-002 |
| Earthquake end | `w_tk.c:700-712`, `earthquake_delay` 3,000 ms | `ShakeNow` back to 0, so the number of shaken frames | 3,000 ms of virtual time. In the original, frames are 50 ms apart while shaking, so about 60 frames; the headless reference gives 120 (section 6) |
| Fire bombs | `res/micropolis.tcl:4925-4930`, `after 300/600/900` | Three more `sim FireBomb` calls (Hamburg) | At virtual 300, 600 and 900 ms |
| `RandomlySeedRand()` | `s_sim.c:1227-1233` | The random-number seed | Replaced by the injected seed (`-S`) |
| `start_time`, `beat_time`, `now_time` | `sim.c`, `s_gen.c`, `s_fileio.c`, `w_stubs.c` | Nothing hashed | Not modelled |
| Mayor's bobbing icon | `w_editor.c:1068-1070` | Drawing only | Not modelled |
| Budget dialog auto-cancel | `res/micropolis.tcl:1586-1680`, 30 s | Whether the budget dialog cancels itself | Not modelled yet; the headless reference keeps the dialog open (paused) |

Two consequences:

- **The virtual clock is simulation state.** Through `flagBlink` and
  `TickCount()`, the same city with the same inputs diverges if frames
  are spaced differently in virtual time. The priority setting is
  therefore a simulation input, and so is anything that sets `NeedRest`
  or `ShakeNow`. Scripts fix the priority in their header, like the
  speed.
- **The original's real frame spacing was never exact.** In the X11 game
  a frame's own run time adds to `delay`, so earthquakes, message
  timeouts and blink phases depended on the machine. The virtual clock
  fixes the spacing at exactly `delay`. That is a stub-spec decision
  (`docs/STUB_SPEC.md`, M0b). On a fast machine the difference is about
  0.1 ms a frame (section 4).

## 4. Real-time pace

Measured from the GUI game on a fast x86 host (`spike/guipace/README.md`,
PR #9). The pace is set by the timer, not by the city: Kobe and Haight
agree within 1% at priorities 0-3.

| Priority | Speed | Frames/s | Steps/s | Seconds per game year |
| --- | --- | --- | --- | --- |
| 0 | 1 / 2 / 3 | 2.0 | 0.4 / 0.7 / 2.0 | 2,094 / 1,151 / 390 |
| 1 | 1 / 2 / 3 | 10.0 | 2.0 / 3.4 / 10.0 | 384 / 228 / 77 |
| **2 (default)** | **1 / 2 / 3 (default)** | **39.8** | **8.0 / 13.3 / 39.8** | **96 / 58 / 19.3** |
| 3 | 1 / 2 / 3 | 197 | 39.4 / 65.8 / 196.5 | 19.5 / 11.7 / 3.9 |
| 4 | 1 | about 13,000 | about 2,600 | 0.3 (machine-bound) |

Frames/s at priorities 0-2 is 1 / (`sim_delay` + about 0.1 ms).
Priorities 3 and 4 depend on the machine; on 1990s hardware they would
be slower.

**The original's normal speed** (priority 2, speed 3) is 39.8 frames and
39.8 sim steps a second: a game year in 19.3 s. That is the number
PORT_PLAN's speed grade and M2's full-speed target use.

## 5. On the 3DO

The 3DO displays at 60 Hz (NTSC), 16.7 ms a display frame. The
original's frames are 25 ms apart at the default priority, 40 a second.
Section 3 requires the simulation's frame spacing to stay exactly
`delay` in virtual time, whatever the display does. Proposed, for the
owner and STUB_SPEC to decide:

1. **Run sim frames on the virtual clock, show them at 60 Hz.** Keep a
   virtual-time account: each display frame adds 16,667 us of real
   time; whenever the account reaches the next sim frame's deadline,
   run that frame and advance its virtual time by exactly `delay`. At
   priority 2 that is 2 sim frames every 3 display frames: 40 a second,
   the original's rate within 0.5%. Real time only decides *when* a frame
   runs, never its virtual timestamp, so traces don't depend on the
   3DO's speed.
2. **Falling behind changes the pace, never the result.** If a sim
   frame's work overruns, the account carries the debt and the game
   runs slower, as the original did on a slow machine. A cap on the
   debt (for example 3 sim frames) keeps input responsive. PORT_PLAN's
   amber grade (time-slicing the heavy phases across display frames)
   works inside this scheme, as long as each sim frame still completes
   before the next one starts and before any input is applied.
3. **Which priorities the port offers.** Priorities 0-2 are timer-bound
   and portable. Priorities 3 and 4 skip screen updates to run faster
   than the screen; on the 3DO they would only mean "as fast as the
   CPU allows". Proposal: offer the three speeds at priority 2, plus
   pause, and keep priorities 0, 1 and 3 as script and debug settings.
   Priority is a simulation input (section 3), so whatever the menu
   offers, saves and scripts record it.
4. **Inputs land between frames.** A script input "at frame N" applies
   after frame N's checksum and before frame N+1, on the same virtual
   time as frame N. Inputs while paused land with no frame in between,
   in order. Tool inputs also set `NeedRest = 5` (section 2), which
   spaces the next 5 frames 50 ms apart.

## 6. The headless reference differs: no 50 ms rest

**Finding (M0b).** The 50 ms minimum of section 2 never applies in the
headless reference. `ReallyStartMicropolisTimer` tests `NeedRest` and
`ShakeNow` inside a loop over `XDisplays` (`w_tk.c:603-617`). The
headless driver makes a fake display for its views
(`ref/patches/headless/driver.c:95-113`) but never links it into
`XDisplays`, so the list is empty, the loop body never runs, and every
frame is `sim_delay` apart.

Evidence, 2026-12-10:

- **Reference.** The reference was relinked with a wrapper around
  `Tk_CreateMicroTimerHandler` that logs the delay it is asked for
  (a scratch build; nothing committed). Haight ran with an earthquake
  at virtual 5 s. All 400 frames asked for 25,000 us, including the 10
  with `NeedRest` set after play started and the 120 with `ShakeNow`
  set.
- **Original.** The GUI game's pace log (PR #9,
  `build/guigame/pace-kobe.log`, 20 ms samples) shows frames 1-10 after
  play started arriving 40 and 60 ms apart, 50 ms on average. After
  that they arrive 20 and 40 ms apart, 25 ms on average.

Effects on the reference:

- An earthquake lasts 120 frames instead of about 60. Every shaken
  frame makes `2 x ShakeNow` `Rand(16)` calls per visible view
  (`M0A_REFERENCE.md`), so after a quake the reference's random stream
  is not the original's.
- The first 10 frames after play starts are 25 ms apart in virtual
  time instead of 50, which shifts `flagBlink` and `TickCount()` for
  the rest of the run.

`ref/patches/README.md` ("Virtual clock") and `M0A_REFERENCE.md` say
frames are 50 ms apart while shaking; that describes the original, not
what the reference does.

The fix belongs to the patch layer, which is protected: a reference
PR for the owner to approve. It must make the reference take the 50 ms
branch with one display, as the original does, without making the
other `XDisplays` loops (`w_x.c:151-195`, `UpdateFlush`) touch a fake X
connection. It will change the reference's state hashes from the first
frame after play starts, so anything that records expected hashes
(`spike/fz1speed/expected.sh` regenerates them; there are no golden
traces yet) must be regenerated after it lands.

## Open items

- The headless reference's missing 50 ms rest (section 6): reference PR.

- The budget dialog's 30-second auto-cancel runs on wall time in the
  original (section 3). STUB_SPEC has to say whether the port models it
  (on the virtual clock) or leaves the dialog open, as the headless
  reference does now.
- Priority 4's speeds 2 and 3 were not measured (the game's console was
  starved, PR #9). They are machine-bound and not a target.
