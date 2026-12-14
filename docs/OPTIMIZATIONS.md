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
drawn, 5,120 steps (320 rounds of 16), after `animateTiles` was made
faster:

| Part | Kobe, ms a step | Deadwood, ms a step | Worst single step, ms |
| --- | --- | --- | --- |
| `MapScan`, 8 steps in 16 | 27.0 | 23.0 | 88 |
| `animateTiles`, every step | 13.5 | 4.8 | 17 |
| `DoPowerScan`, once in 80 steps | 6.6 | 9.4 | 754 |
| `PTLScan`, once in 272 | 0.7 | 0.7 | 194 |
| `PopDenScan`, once in 304 | 0.5 | 0.5 | 140 |
| Everything else | 1.0 | 0.6 | |
| **Total** | **49.2** | **39.0** | |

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
| A whole step, as a result | 74.5 to 49.2 ms | 59.8 to 39.0 ms |

About 95% of Kobe's animated tiles are water, trees and empty roads, which
the original replaces with themselves in every step.

## To do

Gains marked "measured" come from trying it. The rest is only the time the
part takes now, which is the most there is to gain.

| # | What | Gain | Risk and notes |
| --- | --- | --- | --- |
| 1 | **Shelved (owner, 2026-12-14): let the compiler load 16-bit values in one instruction** (`-za0` in place of `-za1`). The ARM60 has no 16-bit load, so each one is now two byte loads. | Measured in Opera: 5% of every step (Kobe 49.2 to 46.7 ms) | The test disc built with it (`loadtest-one`) didn't load on the FZ-1, and the same disc without it (`loadtest-now`) worked. So the option is the likely cause, though a bad copy of the one disc isn't ruled out. It works in Opera, so Opera can't be trusted to show this fault. The port keeps `-za1`. |
| 2 | **`MapScan`: power flags.** The original never clears `NewPower`, so `SetZPower` runs for every wired tile in every round, over 4,000 calls. Put it inline, and write the tile only if the flag changes. | Part of 27 ms | Low. The flag must still be worked out each time, because other code rewrites tiles. |
| 3 | **`MapScan`: roads.** `DoRoad` runs 2,600 to 4,300 times a round, and most calls change nothing. Keep the tile and its position in local variables, and walk each column with a pointer. | Part of 27 ms | Low. `SMapX`, `SMapY`, `CChr` and `CChr9` are state, so they must hold the same values afterwards. |
| 4 | **Traffic.** In Kobe each round makes about 3,000 road steps (`TryGo`), each through `GetFromMap`, `RoadTest` and `MoveMapSim`. Join them into one function. | Part of Kobe's 27 ms | Medium. Every random number must be drawn at the same point. |
| 5 | **`DoPowerScan`: the same for the power grid.** `TestForCond` moves there and back through globals for each neighbour. Use pointers and local variables. | Part of 6.6 to 9.4 ms, and the worst step by far (754 ms) | Medium. The order of the search decides which zones go dark when power runs short. |
| 6 | **The smoothing passes** (`DoSmooth`, `DoSmooth2` and the rest), used by `PTLScan` and `PopDenScan`. Walk rows with pointers. | Part of 1.2 ms, and of worst steps of 140 to 194 ms | Low. It shortens the long steps more than the average. |
| 7 | **Load the map's palette once a row, not once a tile** (`docs/DRAWING.md`, section 3). `mapview.c` still loads it for every tile. | Measured in PR #27: 0.3 ms a picture on the FZ-1. Opera doesn't show it. | Low. |
| 8 | **Draw less when nothing moves.** Draw 15 pictures a second, not 20, when the view is still, or reuse the cel positions. | At 15 a second, about 60 ms of each second | The owner chooses the rate at M3. |
| 9 | **Other build options**: optimise for speed (`-Otime`), and no stack checks. | Measured: 1% together, on top of 1 | Low. Without stack checks an overflow goes unnoticed, so test builds should keep them. |
| 10 | **Skip `DoPowerScan` when nothing it reads has changed.** | Most of 6.6 to 9.4 ms | High. Every place that changes a wired tile, a power plant or the stack must be known, and the scan's other effects (`NumPower`, its message, `SMapX`) kept. Only if 5 isn't enough. |
| 11 | **`animateTiles`: keep a list of the tiles that change.** | Part of 4.8 to 13.5 ms | High. Every write to the map would have to keep the list right. |
| 12 | **Write the hottest loops in ARM assembly.** | Not known | The owner's decision: `core/` is C89 only. The C version would stay, for the PC and as the thing to compare with. |

Items 2 to 5 come first. Together they act on nearly all of the 49 ms.
Kobe needs to lose about half of it to reach normal speed before drawing,
and that isn't certain.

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
