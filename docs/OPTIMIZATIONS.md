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
  FZ-1 for the simulation. Confirm on the FZ-1.

## Where the time goes

The original's normal speed allows **25.1 ms** a step. Opera, nothing
drawn, 5,120 steps (320 rounds of 16), after the work under "Done":

| Part | Kobe, ms a step | Deadwood, ms a step | Worst single step, ms |
| --- | --- | --- | --- |
| `animateTiles`, every step | 13.5 | 4.8 | 17 |
| `MapScan`, 8 steps in 16 | 12.8 | 10.9 | 41 |
| `DoPowerScan`, once in 80 steps | 1.9 | 2.6 | 209 |
| `PTLScan`, once in 272 | 0.7 | 0.7 | 194 |
| `PopDenScan`, once in 304 | 0.5 | 0.5 | 140 |
| Everything else | 1.0 | 0.6 | |
| **Total** | **30.4** | **20.0** | |

- The figures leave out what isn't ported yet or isn't in the preview:
  sprites, demand, the budget, evaluation and messages.
- Deadwood grows far more here than in play, because the preview's demand
  never falls.
- Drawing comes on top: about 12 ms a picture in Opera, so roughly another
  quarter of the time at 20 pictures a second.

## Done

| What | Kobe | Deadwood |
| --- | --- | --- |
| `animateTiles`: eight tiles to a test, two to a load, and no table lookup or write for tiles that can't change | 38.5 to 13.5 ms | 25.5 to 4.8 ms |
| `MapScan`: its state in local variables, and no call for a road or wire that wouldn't change | `MapScan` 27.0 to 20.2 ms | 23.0 to 13.5 ms |
| `TryDrive`: one loop in place of six functions, reading the tiles around each place once | 20.2 to 13.3 ms | 13.5 to 11.7 ms |
| `MapScan`: a cheaper way to find `y` | 13.3 to 12.8 ms | 11.7 to 10.9 ms |
| `DoPowerScan`: one loop in place of three functions, looking at each neighbour without moving to it | 6.6 to 1.9 ms | 9.4 to 2.6 ms |
| Its longest step | 527 to 153 ms | 754 to 209 ms |
| **A whole step, in all** | **74.5 to 30.4 ms** | **59.8 to 20.0 ms** |

About 95% of Kobe's animated tiles are water, trees and empty roads, which
the original replaces with themselves in every step.

## To do

Gains marked "measured" come from trying it. The rest is only the time the
part takes now, which is the most there is to gain.

| # | What | Gain | Risk and notes |
| --- | --- | --- | --- |
| 1 | **Shelved (owner, 2026-12-14): let the compiler load 16-bit values in one instruction** (`-za0` in place of `-za1`). The ARM60 has no 16-bit load, so each one is now two byte loads. | Measured in Opera: 5% of every step (Kobe 49.2 to 46.7 ms) | The test disc built with it (`loadtest-one`) didn't load on the FZ-1, and the same disc without it (`loadtest-now`) worked. So the option is the likely cause, though a bad copy of the one disc isn't ruled out. It works in Opera, so Opera can't be trusted to show this fault. The port keeps `-za1`. |
| 2 | **Done.** `MapScan`: power flags. | | |
| 3 | **Done.** `MapScan`: roads. | | |
| 4 | **Done.** Traffic. | | |
| 5 | **Done.** `DoPowerScan`. | | |
| 6 | **The smoothing passes** (`DoSmooth`, `DoSmooth2` and the rest), used by `PTLScan` and `PopDenScan`. Walk rows with pointers. | Part of 1.2 ms, and of worst steps of 140 to 194 ms | Low. It shortens the long steps more than the average. |
| 7 | **Load the map's palette once a row, not once a tile** (`docs/DRAWING.md`, section 3). `mapview.c` still loads it for every tile. | Measured in PR #27: 0.3 ms a picture on the FZ-1. Opera doesn't show it. | Low. |
| 8 | **Draw less when nothing moves.** Draw 15 pictures a second, not 20, when the view is still, or reuse the cel positions. | At 15 a second, about 60 ms of each second | The owner chooses the rate at M3. |
| 9 | **Other build options**: optimise for speed (`-Otime`), and no stack checks. | Measured: 1% together, on top of 1 | Low. Without stack checks an overflow goes unnoticed, so test builds should keep them. |
| 10 | **Skip `DoPowerScan` when nothing it reads has changed.** | Most of 1.9 to 2.6 ms | High. Every place that changes a wired tile, a power plant or the stack must be known, and the scan's other effects (`NumPower`, its message, `SMapX`) kept. Hardly worth it now that 5 is done. |
| 11 | **`animateTiles`: keep a list of the tiles that change.** | Part of 4.8 to 13.5 ms | High. Every write to the map would have to keep the list right. |
| 12 | **Write the hottest loops in ARM assembly.** | Not known | The owner's decision: `core/` is C89 only. The C version would stay, for the PC and as the thing to compare with. |

Item 6 comes next. The longest steps are now `DoPowerScan` (209 ms),
`PTLScan` (194) and `PopDenScan` (140), and 6 shortens the last two. For the
average, what is left is `animateTiles` and `MapScan`. Kobe needs to lose
another 5 ms to reach normal speed before drawing.

**What is left in `MapScan`** (ms a round of 16 steps, found by leaving parts
out, before the cheaper `y`): of Kobe's 212, zones 127 and the walk over the
tiles 80. Of Deadwood's 182, zones 66 and the walk 106. The zones' time is
spread over many small functions.

### To try: two tiles per load

**Tried in `MapScan` (2026-12-14) and not used:** passing over pairs of tiles
below `FLOOD` (dirt, water, trees) with one load. A step took 35.2 ms in Kobe
and 27.4 in Deadwood, against 35.1 and 26.9 for the simple loop. It isn't
measured in `PopDenScan` yet.

**The idea:** where a loop goes through the map in order, load a 32-bit word
from an address divisible by 4 and split it into two tiles in C. The compiler
makes that one load with or without `-za0`. `animateTiles` already does it.

**Where it could fit:**
- `PopDenScan`'s search for zones. It only reads the map, so nothing
  can change the second tile of a pair.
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

### To try: two tiles per load

Not measured yet, so the gain is unknown. Measure it before adopting it.

**The idea:** where a loop goes through the map in order, load a 32-bit word
from an address divisible by 4 and split it into two tiles in C. The compiler
makes that one load with or without `-za0`. `animateTiles` already does it.

**Where it could fit:**
- `MapScan` (items 2 and 3). Most of its time may go on the work for each
  tile, not on loading it. `DoZone`, `DoFire` and others also change tiles
  ahead of the scan, so the second tile of a pair must be loaded again after
  any call that can write the map.
- `PopDenScan`'s search for zones. It only reads the map, so it's the simpler
  one to try first.
- Not the traffic or power scans, which jump around the map.

**How to judge it:** use the `bench` target, and compare three builds: `-za0`
alone, two tiles per load alone, and both. `-za0` already removes half of the
loads' cost, so the gain on top of it may be small. Keep it only if it is
clearly faster with the build option the port ends up using.

### To try: `animateTiles` in ARM assembly

The experiment for item 12. Do it after the `MapScan` work in C (items 2 to
4), which has more to gain.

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

If it passes, `DoPowerScan` is the next candidate, once its C version is
tuned (item 5).

## Tried and not used

- **`animateTiles`, two tiles to a load with no other change** (the
  time-slicing prototype): 24 ms in Kobe, against 16 for the version used,
  on the same map.
- **Remembering the last pair of tiles that didn't change:** no faster in
  Kobe, and slower in small cities.
- **`-Otime` without `-za0`:** 0.6%.
