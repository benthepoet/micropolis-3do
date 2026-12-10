# M0a: headless reference build

Status of the PC side of M0a: the pinned original builds headless, prints
per-frame checksums, and gives identical results across repeated runs and
across gcc and clang at `-O0` and `-O2`. This file also records what
building it revealed, for TIMEBASE, STUB_SPEC and FUNCTION_MAP in M0b.

## How to run it

```sh
container/build.sh                       # pinned image, tag ref-71419f5-dk-e997dc3-r3
container/run.sh make -C ref/build       # gcc -O0 reference -> build/ref-gcc-O0/refsim
container/run.sh build/ref-gcc-O0/refsim -H ref/micropolis-activity \
    -T ref/patches/headless/headless.tcl -s 2 -S 7 -f 5000 -c build/calls.txt
container/run.sh ref/build/crosscheck.sh # four builds x 16 start conditions
```

Each output line is `frame CityTime TotalFunds hash`. `-c` writes the UI
call log, one `frame<TAB>Tcl command` per line.

## Results against the M0a gate

| Check | Result |
| --- | --- |
| Reference builds unmodified | Yes, with `-std=gnu89` (reference PR `ref/gnu89-flag`). Every `src/sim` file in upstream's build list, plus Tcl 6.4, compiles with no source changes. |
| Repeatable | Yes. A second gcc `-O0` run gives an identical trace for all 16 cases. |
| gcc/clang x `-O0`/`-O2` | Identical for all 16 cases: 8 scenarios run to their end, `haight`/`kobe`/`radial`/`linecity` and 4 generated seeds for up to 30,000 frames. Requires `-fno-toplevel-reorder` for gcc `-O2`; see BUG-001. |
| UBSan (`undefined,bounds`) | One finding, BUG-001. 11 start conditions, 20,000 frames each. |
| valgrind memcheck | Clean (scenario 2, `kobe`, generated seed 42; 2,000 frames each). |

A full 30,000-frame run takes under 2 s, with the hash computed every frame.

**What "identical" covers.** The cross-check runs the start paths with no
player input. The scenarios run until they pause on their end-of-scenario
dialog, the bundled cities run 30,000 frames, and the generated maps are
empty cities that only age. It does not exercise tools, budget-dialog
answers, disasters started on demand, or save and load. Those need the
script format and input layer from M0b/M0c, and the cross-check must be
extended to them before this claim covers the whole simulation.

**Pinned image.** `container/` pins gcc, clang, the i386 tools and,
since `m0a/norcroft-core`, the 3do-devkit with native Norcroft. Wine is
not installed; see `docs/M0A_NORCROFT.md` for the decision this needs.

Still open for M0a: the Norcroft compile of the original core, the
devkit ISO boot on the FZ-1, the FZ-1 speed test, and measuring the GUI
game's pace at each speed. Those come on other branches. The GUI pace is
measured in `spike/guipace/README.md`: 39.8 steps/s (a game year in
19.3 s) at the default priority and speed.

## Findings for M0b

### The display uses the simulation's random numbers

These all call `Rand`/`Rand16`, which share the simulation's generator:

| Where | When | Effect |
| --- | --- | --- |
| `w_editor.c:906-909` `DoUpdateEditor` | Every update of every visible editor view while `ShakeNow > 0` | 2 x `ShakeNow` calls per view per update |
| `w_map.c:397-400` `DoUpdateMap` | Same, for map views | Same |
| `g_map.c:294-296` `ditherMap` | Map redraws on a monochrome display | `m_width + 1` calls |
| `w_x.c:317-321` colormap setup | A colour can't be allocated | 1 call per colour |
| `res/micropolis.tcl` `UIGenerateNewCity`, `UIReallyStartGame` path | New-city and splash flows | `sim Rand` from Tcl |

So the number of open views, their update schedule and the display type
are simulation inputs. The 3DO port has one screen, so its core must make
the same RNG calls the reference's fixed view setup makes, even though it
draws differently. That needs a core seam, owned by FUNCTION_MAP.

### Tile animation runs from the editor view

`animateTiles()` runs only inside `DoUpdateEditor` (`w_editor.c:872-875`),
once per `sim_update` when `DoAnimation && SimSpeed && !heat_steps`. A
city with no visible editor doesn't animate.

### Display code that writes simulation state

These belong in the "split" column of FUNCTION_MAP:

- `w_update.c` `ReallyUpdateFunds`: clamps `TotalFunds` to 0 when negative.
- `w_update.c` `updateDate`: wraps the year at 1,000,000 and calls
  `doMessage()`. It runs from `DoUpdateHeads` on every `sim_update`, and
  from `sim UpdateHeads`.
- `w_graph.c` `InitGraphMax`: clamps negative history values to 0. It is
  called by `InitWillStuff`.
- `w_tk.c` `DoEarthQuake`: sets `ShakeNow` and schedules `StopEarthquake`
  on a 3000 ms Tk timer.

### Frame timing (for TIMEBASE)

- A frame is one `sim_loop(1)`, called from the Tk timer
  `MicropolisTimerProc` while `SimSpeed != 0`. It runs `SimFrame()`, then
  `MoveObjects()`, then `sim_update()`.
- `SimFrame` skips 4 of every 5 frames at speed 1 and 2 of every 3 at
  speed 2 (`Spdcycle`). At speed 3 every frame runs one of the 16
  `Simulate` phases, and `CityTime` advances in phase 0.
- `MoveObjects` (sprites) and `sim_update` (animation, heads, messages)
  run every frame, including the frames `SimFrame` skips.
- The timer delay is `sim_delay`, raised to at least 50 ms while
  `NeedRest > 0` or `ShakeNow`. `UIPlayGame` sets `NeedRest 10`, and
  priority 2 (the default) sets `sim_delay` to 25,000 us.
- The earthquake ends on wall-clock time (3000 ms), not after a frame
  count, so in the X11 game its length in frames depends on machine
  speed. The stub spec must fix it; the virtual clock gives 50 ms frames.

### State manifest (M0b)

The provisional hash in `ref/patches/headless/statehash.c` is a
hand-written list. The M0b `tests/STATE_MANIFEST` must include at least
everything it hashes, and in particular `ProblemTaken`. BUG-001 reads
`ProblemTaken[0]` as simulation input.

### Virtual-clock readers

`flagBlink` (`sim.c` `sim_update`) and the editor's `BobHeight` offset
(`w_editor.c`) read `now_time.tv_usec`. Both are display-only, but
`flagBlink` is in the provisional hash, so the hash depends on the
virtual-clock model. The stub spec has to record that model.

### UI flows the stub spec must script

Each of these pauses the simulation until the player answers:
`UIShowBudgetAndWait` (budget when funds are short), `UILoseGame` (seen at
the end of every scenario run with no player input), the splash and
scenario picker, and `UIWinGame`. The budget dialog's Tcl also runs a
budget timer (`StartBudgetTimer`) that is not mirrored yet.
