# spike/fz1speed: M0a speed test ISO

The M0a speed check (PORT_PLAN, "M0a pass/fail criteria"): the original
sim core, compiled with Norcroft, runs a large city on the FZ-1 with its
frame time on screen. It is the ARMulator refsim (`spike/armrefsim`) on
Portfolio instead of the ARMulator: the same objects, the same headless
Tcl layer, no rendering. Every run ends by comparing its last state line
with the gcc reference, so a speed figure only counts if the result is
also identical.

```sh
container/run.sh make -C spike/armrefsim      # the objects this reuses
container/run.sh make -C spike/fz1speed       # build/fz1speed/micropolis-speedtest.iso
```

The build is reproducible: two clean builds give the same ISO, sha256
`3d13ba3de79b734424405f5085ca846a805737fe88fb893a50a93d547cfa1be2`.

## What it does

A menu lists 24 runs: the 8 scenarios and 16 bundled cities. Up/Down
choose; A, B, C or Start runs. (Emulators map the 3DO pad differently,
so any action button starts.) Each run is the refsim command line

```
refsim -H sim -T sim/headless.tcl -S 7 <-s N | -l city> -f 38400 -e 768
```

that is, 50 game years (48 CityTime steps a year, 16 frames a step) or
until the scenario ends, with a state line every 768 frames. The
progress screen redraws every 64 frames. At the end the results stay on
screen:

- frame, year and funds; heap and stack use; files open at most
- average and worst frame time, and the frame and phase (`Fcycle & 15`)
  of the worst; frames over 8, 16.7 and 33.3 ms
- the worst frame time in each of the 16 phases
- the last state line (`frame citytime funds hash`), the gcc
  reference's, and MATCH or DIFFERENT
- any runtime error in red, the last console lines, and the latest
  failed file open (failed opens are normal while Tcl probes paths)

All text stays inside the CRT title-safe area: 16 px in from the sides
and top, 36 characters a line, 23 rows ending at y = 222. Overscan hides
the edges of the picture on a TV, so a photo of the screen shows every
line in full.

A frame is timed from `SimFrame` to the end of `MoveObjects`, with the
microsecond timer. Calls into the Tcl interface inside it (the headless
stubs) are timed separately and shown as "Tcl UI"; the "worst without
Tcl UI" figure is the one PORT_PLAN grades, because the port replaces
that layer.

Six cities have no state line in the reference run (bruce, freds,
med_isle, ndulls, neatmap, splats) and are left out. `expected.sh`
generates `expected.h` by running the gcc refsim from the disc directory,
because the hash covers the city's file path.

## How it's built

- armrefsim's sim, Tcl and runtime objects, unchanged, except three
  rebuilt here: `sim.c` (its `main` renamed, and `SimFrame` and
  `MoveObjects` routed through the timing wrappers), `tk_events.c`
  (`TclRealEval` routed through its wrapper) and `driver.c` (`main`
  renamed).
- `st3do.c` replaces the ARMulator's Demon SWIs with Portfolio:
  - files: `OpenDiskFile` and a whole-file `CMD_READ` into the heap,
    read-only. Doubled slashes are collapsed first: the sim builds
    `sim/res/` + `/stri.301`, which Linux accepts and Portfolio does not.
  - console: `kprintf`, also captured for the results screen.
  - time: `GetUSecTime`. Exit: the results screen.
- The heap is the largest DRAM block less 128 KB for Portfolio, set up
  before any Portfolio call: the runtime's `malloc` replaces Portfolio's
  in this link, so `CreateBasicDisplay` already allocates from it.
- Stack 256 KB (`modbin --stack`). The build has no stack checks, so
  `main` paints the stack and the results show the deepest use.
- Link checks, after `armlink`: the BUG-001 pad sits right after
  `ProblemVotes` as in armrefsim, the 3DO header is at 0x80, and `exit`
  is the runtime's, not `cstartup.o`'s.
- The disc is the devkit's `takeme/` plus `LaunchMe` and `sim/` (`res/`
  without the `dejavu-lgc` fonts, whose names are too long for OperaFS;
  `cities/`; `headless.tcl`).

None of the 3DO files are committed. They come from the pinned image.

## Opera results (not authoritative)

2026-12-08, from build `74518153`. Since then the results screen moved
inside the title-safe area, and PR #11 fixed the reference's 50 ms rest.
That fix changed the simulation (both the Norcroft build and the gcc
reference use the same patch layer), so the hashes below are from the
old reference: the current ISO expects Kobe `38400 71432 50409
e5dd3685` and Scenario 1 `22272 1394 15030 9ed7e2f6`. The timings are
of the same code, apart from a few frames' rest.
PORT_PLAN grades on the FZ-1 only; these show the test works and where
the time goes.

| Run | Result | Avg | Worst (phase) | Over 16.7 ms | Over 33.3 ms |
| --- | --- | --- | --- | --- | --- |
| Scenario 1 | MATCH `22272 1394 15030 28e15602` | 7.8 ms | 153 ms (12) | 2,584 of 23,034 | 477 |
| City kobe.cty | MATCH `38400 71432 50409 5fa46675` | 24.6 ms | 526 ms (11) | 16,432 of 38,400 | 99… (cut off on screen; 9,620 on the FZ-1) |

Kobe's worst per phase (ms): 0 40, 1 77, 2 74, 3 81, 4 77, 5 83, 6 61,
7 44, 8 40, 9 48, 10 10, 11 526, 12 180, 13 30, 14 137, 15 30.

Memory for Kobe: image 321 KB code and constants, 12 KB data, 27 KB
zero-init; heap peak 107 KB (this includes each file read while open);
stack 6 KB. That is about 475 KB with the Tcl layer the port drops.

## Running it on the FZ-1

1. Copy `build/fz1speed/micropolis-speedtest.iso` to the ODE's storage.
2. Boot it. The menu appears after the banner.
3. Run `City kobe.cty` (the largest bundled city), then one scenario.
4. Photograph the results screen of each.

Record in the PR: MATCH or DIFFERENT, the worst frame and its phase, the
worst without Tcl UI, the per-phase table, and heap and stack use.
