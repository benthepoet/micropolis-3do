# M0a results: feasibility spike

M0a asked whether the original Micropolis simulation, compiled with the
3DO's own compiler, runs correctly and fast enough on a real FZ-1
(`docs/PORT_PLAN.md`, M0a row and "M0a pass/fail criteria"). Each check
is graded green, amber or red as the plan defines them. Hardware figures
are from the owner's FZ-1 (Panasonic FZ-1 through a Fixel-based ODE,
Sony WEGA CRT, composite) on 2026-12-10.

**Outcome: pass.** Four checks are green. Speed is amber, graded by the
owner on 2026-12-10, with two named tasks below.

## Grades

| Check | Grade | Evidence |
| --- | --- | --- |
| Boot | **Green** | The devkit-built test ISO boots on the FZ-1 through the ODE and shows the original tile sheet with correct colours; paging and the frame counter work (PR #7). |
| Repeatable reference | **Green** | The headless PC reference gives identical state lines and call logs across gcc and clang at `-O0` and `-O2`, 16 cases x 30,000 frames, every run (PR #2, `docs/M0A_REFERENCE.md`; rerun after every patch-layer change, latest PR #11). |
| Compiler changes | **Green** | The original sim core compiles under native Norcroft ARM C 4.91 (build 130) with header and type shims only; 0 functions restructured (PR #3, #4, `docs/M0A_NORCROFT.md`). |
| Memory | **Green** | Kobe after 50 years: 321 KB code and constants, 12 KB data, 27 KB zero-initialised, heap peak 107 KB, stack 6 KB: about 470 KB, under the 512 KB line, and that includes the Tcl layer the port drops (PR #8). |
| Speed | **Amber** (owner, 2026-12-10) | See below. |

Correctness on hardware was not a graded check, but it holds: the
Norcroft build of the original matched the gcc reference's final state
on the FZ-1 for Kobe (38,400 frames, 50 years) and Scenario 1 (23,034
frames). In the ARMulator it matched on all 16 cross-check cases (PR #6,
PR #11).

## Speed

Measured on the FZ-1 with the speed test ISO (PR #8): the original code,
Norcroft `-O2`, soft-float, no rendering, every frame a simulation step
(the original's fastest speed). A frame is `SimFrame` plus
`MoveObjects`; the Tcl interface calls inside it were 0 ms in both worst
frames.

| | Kobe (largest bundled city) | Scenario 1 |
| --- | --- | --- |
| Average frame | 24.3 ms | 7.6 ms |
| Worst frame | 517.6 ms, phase 11 (`DoPowerScan`) | 154.8 ms, phase 12 (`PTLScan`) |
| Frames over 33.3 ms | 9,620 of 38,400 | 477 of 23,034 |
| Other heavy phases | 12 `PTLScan` 180.6 ms; 14 `PopDenScan` 137.6 ms; 1-8 `MapScan` up to 83.3 ms | 14 `PopDenScan` 129.5 ms |

The original's pace (PR #9, `docs/TIMEBASE.md`): about 40 steps a second
at Fast (25.1 ms a step), 13.3 at Medium, 8.0 at Slow.

What that means:
- Small and medium cities fit easily at every speed.
- At Medium and Slow even Kobe fits on average (24 ms of a 75 ms step).
- At Fast, Kobe's simulation alone takes 24.3 of its 25.1 ms, leaving
  nothing for drawing, so the largest late-game cities run slower than
  the original at Fast.
- At Fast the power scan runs every 80 frames (`SpdPwr[3] = 5` cycles of
  16), so a city Kobe's size stalls about half a second roughly every
  2 seconds; `PTLScan` and `PopDenScan` add smaller stalls.

That is past the amber band's 33 ms worst frame, but not red as the
plan defines it: the simulation keeps up with the original's normal
speed for all but the largest cities at the fastest setting. The owner
graded it amber.

Opera matched the FZ-1 to within about 3% on every figure (Kobe average
24.6 vs 24.3 ms, worst 526 vs 518 ms; Scenario 1 identical over-33 ms
counts), so speed work can be measured in the emulator and confirmed on
hardware.

### Named tasks

1. **Optimise the hot scans.** `DoPowerScan` first, then `MapScan`,
   `PTLScan` and `PopDenScan`. Each optimisation is a dedicated PR, proven
   identical by the function-level comparison and the trace suite. Time
   per phase is logged from M2 on (PORT_PLAN M2), and the target worst
   frame is set there.
2. **Slow down gracefully until then.** When a step takes longer than
   its share of real time, the port runs slower than the original rather
   than skipping or reordering anything, using TIMEBASE's capped
   catch-up (`docs/TIMEBASE.md`, section 5).

## Other findings

- **Soft-float.** The devkit has no floating-point or `long long`
  helpers, so the port carries its own C89 IEEE soft-float matching the
  PC's SSE2 results (PR #5, `docs/M0A_SOFTFLOAT.md`).
- **BUG-001.** `VoteProblems` writes one element past an array. Norcroft
  lays the globals out differently from gcc, so the port must reproduce
  the reference's layout explicitly (`docs/BUG_REGISTER.md`).
- **BUG-002.** `TickCount` overflows; the port must compute it the same
  way (`docs/BUG_REGISTER.md`, PR #10).
- **The reference's 50 ms rest.** The headless reference skipped the
  original's 50 ms frame rest during `NeedRest` and earthquakes; fixed in
  PR #11.
- **Overscan.** On the owner's CRT about 4-6 px are hidden at the top,
  about 8 px at the left and at least 10-12 px at the bottom of the
  320x240 picture. M1b's safe area must allow for that.

## Owner sign-off

- [ ] M0a passed, speed amber with the two named tasks above.
