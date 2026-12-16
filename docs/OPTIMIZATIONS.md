# Optimisations

What makes the port slow, what has been done about it, and what can be
done later, in the order to try it. `docs/TIMESLICE.md` says how a slow
step is kept from freezing the screen. `docs/DRAWING.md` has the drawing
rules.

## Rules

- Each optimisation is its own PR. The function-level comparison must show
  that the results are identical, and its cases must cover what the new
  code does differently from the original.
- The line-for-line port comes first. Optimise a function only when it has
  been measured.
- Measure in Opera with `container/run.sh make -C platform/preview bench`,
  which times the core with nothing drawn. Opera was within 4% of the
  FZ-1 for the simulation. Confirm on the FZ-1. At the end of each city
  the bench also times single calls of the scans and the smoothing passes.
- Follow the 3do-devkit's notes on the CPU
  (https://github.com/trapexit/3do-devkit/tree/master/docs/devnotes): the
  ARM60 has no caches, no 16-bit loads or stores and no divide
  instruction (a division is a library call of 20 to 140 cycles), and
  only 5 registers are kept for a function's variables. In optimised code:
  - Use `int` for local variables, not `short` or `char`, which need
    extending after each change. Only where the comparison shows the same
    results: the original's `short` data, and any value that wraps at 16
    bits, stay as they are.
  - Read the map as 32-bit words where a loop goes through it in order.
  - Keep divisions out of loops; few variables live at once.

## Where the time goes

The original's normal speed allows **25.1 ms** a step. Opera, nothing
drawn, 5,120 steps (320 rounds of 16), after the work under "Done":

| Part | Kobe, ms a step | Deadwood, ms a step | Worst single step, ms |
| --- | --- | --- | --- |
| `animateTiles`, every step | 13.5 | 4.8 | 17 |
| `MapScan`, 8 steps in 16 | 12.8 | 10.9 | 41 |
| `DoPowerScan`, once in 80 steps | 1.9 | 2.6 | 209 |
| `PTLScan`, once in 272 | 0.3 | 0.3 | 80 |
| `PopDenScan`, once in 304 | 0.2 | 0.2 | 60 |
| Everything else | 1.0 | 0.6 | |
| **Total** | **29.7** | **19.3** | |

- The figures leave out what isn't ported yet or isn't in the preview:
  sprites, demand, the budget, evaluation and messages.
- Deadwood grows far more here than in play, because the preview's demand
  never falls.
- Drawing comes on top: about 12 ms a picture in Opera, so roughly another
  quarter of the time at 20 pictures a second.

**On the FZ-1** (2026-12-14, the preview disc, with the map drawn 20 times a
second): 22 ms a step in Deadwood and 42 in Kobe. They were 67 in Deadwood
before any of this, and 61 in Kobe after `animateTiles` alone. Each is the
average of 16 steps at one moment, so it depends on which steps those were.

## Done

| What | Kobe | Deadwood |
| --- | --- | --- |
| `animateTiles`: eight tiles to a test, two to a load, and no table lookup or write for tiles that can't change | 38.5 to 13.5 ms | 25.5 to 4.8 ms |
| `MapScan`: its state in local variables, and no call for a road or wire that wouldn't change | `MapScan` 27.0 to 20.2 ms | 23.0 to 13.5 ms |
| `TryDrive`: one loop in place of six functions, reading the tiles around each place once | 20.2 to 13.3 ms | 13.5 to 11.7 ms |
| `MapScan`: a cheaper way to find `y` | 13.3 to 12.8 ms | 11.7 to 10.9 ms |
| `DoPowerScan`: one loop in place of three functions, looking at each neighbour without moving to it | 6.6 to 1.9 ms | 9.4 to 2.6 ms |
| Its longest step | 527 to 153 ms | 754 to 209 ms |
| The smoothing passes with no dithering (`DoSmooth`, `DoSmooth2`, `SmoothTerrain`): a pointer down each column, keeping the bytes above and at the place from the step before, and the edges apart. `ClrTemArray` with `memset`. | `DoSmooth` 24.3 to 9.7 ms a call, `SmoothTerrain` 5.9 to 2.4, `ClrTemArray` 5.1 to 0.2 | the same |
| Their longest steps: `PTLScan`, `PopDenScan` | 182 to 149 ms, 139 to 89 ms | 194 to 160 ms, 140 to 90 ms |
| `PTLScan`: the four tiles of each place read two to a word, and `GetPValue` and `GetDisCC` worked out in place | 145 to 72 ms a call | 160 to 79 ms |
| `PopDenScan`: the search for zones two tiles to a word, and the copy into `PopDensity` four bytes to a word | 86 to 54 ms a call | 90 to 60 ms |
| Their longest steps: `PTLScan`, `PopDenScan` | 149 to 77 ms, 89 to 58 ms | 160 to 80 ms, 90 to 60 ms |
| **A whole step, in all** | **74.5 to 29.7 ms** | **59.8 to 19.3 ms** |

About 95% of Kobe's animated tiles are water, trees and empty roads, which
the original replaces with themselves in every step.

## To do

Gains marked "measured" come from trying it. The rest is only the time the
part takes now, which is the most there is to gain.

| # | What | Gain | Risk and notes |
| --- | --- | --- | --- |
| 1 | **Closed (2026-12-16), on trapexit's advice: don't use `-za0`.** Let the compiler load 16-bit values in one instruction (`-za0` in place of `-za1`). The ARM60 has no 16-bit load, so each one is now two byte loads. | Measured in Opera: 5% of every step (Kobe 49.2 to 46.7 ms) | The test disc built with it (`loadtest-one`) didn't load on the FZ-1, and the same disc without it (`loadtest-now`) worked. trapexit advises against it, and against 16-bit values on the 3DO in general, so the option is taken as the cause. It works in Opera, so Opera can't be trusted to show this fault. The port keeps `-za1`. |
| 2 | **Done.** `MapScan`: power flags. | | |
| 3 | **Done.** `MapScan`: roads. | | |
| 4 | **Done.** Traffic. | | |
| 5 | **Done.** `DoPowerScan`. | | |
| 6 | **Done.** The smoothing passes. The passes with dithering (`DonDither`, which the original leaves 0) are still the original's. | | |
| 7 | **Load the map's palette once a row, not once a tile** (`docs/DRAWING.md`, section 3). `mapview.c` still loads it for every tile. | Measured in PR #27: 0.3 ms a picture on the FZ-1. Opera doesn't show it. | Low. |
| 8 | **Draw less when nothing moves.** Draw 15 pictures a second, not 20, when the view is still, or reuse the cel positions. | At 15 a second, about 60 ms of each second | The owner chooses the rate at M3. |
| 9 | **Other build options**: optimise for speed (`-Otime`), and no stack checks. | Measured: 1% together, on top of 1 | Low. Without stack checks an overflow goes unnoticed, so test builds should keep them. |
| 10 | **Skip `DoPowerScan` when nothing it reads has changed.** | Most of 1.9 to 2.6 ms | High. Every place that changes a wired tile, a power plant or the stack must be known, and the scan's other effects (`NumPower`, its message, `SMapX`) kept. Hardly worth it now that 5 is done. |
| 11 | **`animateTiles`: keep a list of the tiles that change.** | Part of 4.8 to 13.5 ms | High. Every write to the map would have to keep the list right. |
| 12 | **Write the hottest loops in ARM assembly.** | Not known | The owner's decision: `core/` is C89 only. The C version would stay, for the PC and as the thing to compare with. |
| 13 | **Done.** `PTLScan`'s own loop. Its second loop, with the `Rand16` for the highest pollution, is the original's. | | |
| 14 | **Done.** `PopDenScan`'s search for zones and its copy into `PopDensity`. | | |
| 15 | **`PTLScan`: look each tile up in a table made from `GetPValue`**, in place of its tests. | Part of the 38 to 44 ms its tests take (measured by leaving them out) | Needs a reference PR: the comparison engine refuses globals and `const` tables that the original lacks. A table on the stack would be 4 KB. |

The longest steps are now `DoPowerScan` (209 ms), `PTLScan` (80) and
`PopDenScan` (60). What is left of `PTLScan` (Kobe, a call): its tile tests
38 ms, the land value 16, the smoothing passes 21 and its second loop 8.
Of `PopDenScan`: the smoothing passes 29, `GetPDen` 12 and the rest of the
search about 12, mostly the work for each zone. A smoothing pass
could lose perhaps a quarter more by doing two columns at once, but it now
takes about 10 ms, once in about 300 steps. For the average, what is left
is `animateTiles` and `MapScan`. Kobe needs to lose another 5 ms to reach
normal speed before drawing.

**What is left in `MapScan`** (ms a round of 16 steps, found by leaving parts
out, before the cheaper `y`): of Kobe's 212, zones 127 and the walk over the
tiles 80. Of Deadwood's 182, zones 66 and the walk 106. The zones' time is
spread over many small functions.

### To try: two tiles per load

**Tried in `MapScan` (2026-12-14) and not used:** passing over pairs of tiles
below `FLOOD` (dirt, water, trees) with one load. A step took 35.2 ms in Kobe
and 27.4 in Deadwood, against 35.1 and 26.9 for the simple loop. Used in
`PTLScan` and `PopDenScan` (items 13 and 14), as part of larger changes.

**The idea:** where a loop goes through the map in order, load a 32-bit word
from an address divisible by 4 and split it into two tiles in C. The compiler
makes that one load with or without `-za0`. `animateTiles` already does it.

**Where it fits:**
- `PopDenScan`'s search for zones (done). It only reads the map, so nothing
  can change the second tile of a pair.
- `PTLScan`'s places (done): each place is a pair of tiles in each of two
  columns.
- Not the traffic or power scans, which jump around the map.

**How to judge it:** use the `bench` target, and compare three builds: `-za0`
alone, two tiles per load alone, and both. `-za0` already removes half of the
loads' cost, so the gain on top of it may be small. Keep it only if it is
clearly faster with the build option the port ends up using.

### To try: `animateTiles` in ARM assembly

The experiment for item 12. The `MapScan` work in C (items 2 to 4), which had
more to gain, is done.

**Why this loop:** it runs every step, makes no calls, draws no random
numbers and doesn't depend on order. The C version is already tuned, so the
result shows what assembly itself adds. The ARM60 can load several registers
with one instruction (`LDM`); the C loads one word at a time.

**Expected, not measured:** about 2 ms a step in Deadwood, where most of the
time goes on tiles with no animation. `LDM` should help less with Kobe's many
animated tiles that don't change.

**How to judge it:**
- The comparison with the original runs on the PC, so it can't check ARM
  code. Make a disc that runs the C and the assembly on the same maps and
  compares every tile, with the cases in `tests/compare/frame.c`.
- **Adopt it only if it saves at least 2 ms a step on the FZ-1**, in Kobe or
  Deadwood, against the C version built with the options the port ends up
  using.
- Adopting it is the owner's decision. The assembly would live in
  `platform/`. The C version stays in `core/`, for the PC and as the
  reference.

If it passes, `DoPowerScan` is the next candidate. Its C version is tuned.

## Tried and not used

- **`animateTiles`, two tiles to a load with no other change** (the
  time-slicing prototype): 24 ms in Kobe, against 16 for the version used,
  on the same map.
- **Remembering the last pair of tiles that didn't change:** no faster in
  Kobe, and slower in small cities.
- **`-Otime` without `-za0`:** 0.6%.
