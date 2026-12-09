# spike/guipace: the original GUI game's pace (M0a)

PORT_PLAN asks M0a to measure how fast the original GUI game runs at each
speed setting, so that the speed check's red line ("cannot keep up with
the original's normal speed") is a real number. This builds the pinned
original game, runs it on a virtual X display, steps it through every
Speed and Priority setting, and logs its own frame and step counters.

```sh
container/build.sh                              # image r3: i386 X libs, Xvfb, bison
container/run.sh make -C spike/guipace          # build the game
container/run.sh make -C spike/guipace measure  # about 18 minutes; writes build/guigame/pace.md
```

## Results

Measured 2026-12-09 in the pinned image (Xvfb, x86-64 host, 32-bit
build). Each setting ran 33 s; the first 3 s are dropped. A frame is
one `sim_loop` (one Tk timer firing); a step is one `Simulate()` phase;
a game year is 768 steps.

Kobe (`cities/kobe.cty`, the largest bundled city):

| Priority (`sim_delay`) | Speed | Frames/s | Steps/s | Seconds per game year |
| --- | --- | --- | --- | --- |
| 0 (500 ms) | 1 slow | 2.0 | 0.4 | 2,094 |
| 0 | 2 medium | 2.0 | 0.7 | 1,151 |
| 0 | 3 fast | 2.0 | 2.0 | 390 |
| 1 (100 ms) | 1 | 10.0 | 2.0 | 384 |
| 1 | 2 | 10.0 | 3.4 | 228 |
| 1 | 3 | 10.0 | 10.0 | 77 |
| **2 (25 ms, default)** | **1** | **39.9** | **8.0** | **96** |
| **2** | **2** | **39.8** | **13.3** | **58** |
| **2** | **3 (default)** | **39.8** | **39.8** | **19.3** |
| 3 (5 ms, skips 20) | 1 | 196.9 | 39.4 | 19.5 |
| 3 | 2 | 197.0 | 65.8 | 11.7 |
| 3 | 3 | 196.5 | 196.5 | 3.9 |
| 4 (5 us, skips 500) | 1 | 13,191 | 2,641 | 0.3 |

Haight (`cities/haight.cty`) gives the same figures to within 1% at
priorities 0–3; at priority 4, which is machine-bound, it ran 13,905
frames/s against Kobe's 13,191 (`build/guigame/pace.md` has both tables, with a `CityTime` cross-check
column: ticks counted against steps / 16).

What this shows:

- **The pace is set by the timer, not the city.** At priorities 0–3,
  frames/s is 1 / (`sim_delay` + about 0.1 ms) for both a large and a
  medium city. On this machine a frame's work is negligible; the game
  waits.
- **Speed only thins out the steps.** `SimFrame` runs a step every
  frame at speed 3, every 3rd at speed 2 and every 5th at speed 1;
  sprites, animation and screen updates still run every frame.
- **The original's normal pace** (the defaults `UIPlayGame` sets:
  priority 2, speed 3) is **39.8 steps/s, a game year in 19.3 s**.
  Medium is 13.3 steps/s and slow 8.0, at the same 39.8 frames/s.
- **Priorities 3 and 4 depend on the machine.** Priority 3 is still
  timer-bound here (5 ms) but would not be on slower hardware. Priority
  4 runs as fast as the CPU allows and redraws every 500 frames. At
  priority 4 the game's event loop starves its Tcl console, so the
  commands for speeds 2 and 3 arrived late and those two settings were
  not measured; speed 1 was.

For the 3DO speed grade: matching the normal pace means 39.8 steps a
second, about 2 steps every 3 display frames at 60 Hz, or 25.1 ms per
step if the simulation had the whole CPU. That is the red line's number.

## How it's built and run

- **Build.** `ref/micropolis-activity/src` is copied to
  `build/guigame/src` and built with its own makefiles (Tcl, Tk, TclX,
  sim), unchanged. Only `CC` and `YACC` are set: `-m32 -std=gnu89
  -fcommon -w`, and `svid_compat.h` forced in. That header declares the
  SVID `matherr` names (`DOMAIN`, `struct exception`, ...) that TclX's
  `tclxfmat.c` uses and glibc 2.27 removed; glibc no longer calls
  `matherr`, so nothing changes at run time. Upstream builds with `-O3`
  (`src/sim/makefile`); that is kept.
- **Probe.** `sim-pace` is upstream's `sim` link (the 43 objects of
  `src/sim/makefile`'s `SRCS` and the two TclX libraries) plus
  `probe.o`. A constructor starts a thread that every 20 ms reads
  `sim_loops`, `Fcycle`, `Spdcycle`, `CityTime`, `SimSpeed`, `sim_delay`
  and `sim_skips` and logs them with a `CLOCK_MONOTONIC` time. It only
  reads.
- **Driving.** `run.sh` starts Xvfb, links the pinned `res/`, `images/`,
  `cities/` and `manual/` into a `SIMHOME`, and runs the game with `-t`
  (Tcl console on stdin) under `script`, because `-t` needs a terminal.
  It types the procs the menus call: `DoLoadCity` and `UIStartLoad` to
  load and play a city, then `SetPriority` and `sim Speed` for each
  setting.
- **Rates.** `pace.py` splits the log by setting and reports frames/s,
  steps/s and seconds per year.

## Findings for M0b

- **Starting with a city file on the command line fails** in the pinned
  source. `res/micropolis.tcl:3164` (`WithdrawScenarioOf`) reads
  `set win WindowLink $head.scenario]`, missing a `[`. `AddPlayer`
  reaches it through `PrepHead` when the game state is already `play`,
  so `sim cities/kobe.cty` stops with a Tcl error. Loading through the
  menu path works. The headless reference never runs this Tcl.
- **The game runs shell commands with bash-only syntax.**
  `res/micropolis.tcl:416-417` runs `xset ... >&/dev/null` through
  `system`, which `/bin/sh` (dash) rejects ("Bad fd number"). The font
  path isn't set, and the game runs on with its fallback fonts.
- **`-t` needs a terminal**: `sim.c:629` sets `sim_tty = isatty(0)`.
