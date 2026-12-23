# Time-slicing

How the 3DO keeps drawing and listening to the controller while a slow
simulation step runs. This is M0a's first named task
(`docs/M0A_RESULTS.md`), due before M2. `spike/timeslice` is the prototype
the figures come from.

## The design in short

**The simulation and the display are two tasks.** The simulation runs in
one, as plain ported code. The display runs in the other, at a higher
priority. The 3DO's system stops the simulation wherever it is when a
picture is due, and carries on from there afterwards.

So nothing in `core/` is cut into slices. The order of the work can't
change, because the simulation never knows it was interrupted.

## Does it work?

Kobe for five game years (3,840 frames) in Opera, drawing the scrolling
map the whole time. Every run ended in the gcc reference's state.

| A picture every | Pictures/s | Late | Longest wait between pictures | Run took |
| --- | --- | --- | --- | --- |
| Nothing drawn | | | | 304 s |
| 4 blanks | 15 | 0 | 67 ms | 378 s (1.24x) |
| 3 blanks | 20 | 0 | 51 ms | 411 s (1.35x) |
| 2 blanks | 30 | 0 | 35 ms | 499 s (1.64x) |
| 1 blank | 60 | 1 of 77,915 | 28 ms | 1,300 s (4.3x) |

Steps of half a second (`DoPowerScan`) no longer freeze the screen.
Drawing the map takes 11.8 ms each time, so a smoother picture is a slower
city.

### On the FZ-1

Run by the owner, 2026-12-13 and 14. Every run ended in the gcc reference's
state.

| A picture every | Late | Longest wait between pictures | Drawing, average and worst | Run took |
| --- | --- | --- | --- | --- |
| Nothing drawn | | | | 294 s |
| 3 blanks | 0 of 8,029 | 53 ms | 12.0 and 13.8 ms | 402 s (1.37x) |
| 2 blanks | 1 of 14,517 | 46 ms | 12.0 and 13.3 ms | 484 s (1.65x) |

The design holds on the hardware. Opera's times are 2 to 4% longer than the
FZ-1's, and its slowdown from drawing is the same to within 2%.

The preview disc (`platform/preview`), which uses the same design and draws
30 pictures a second while the view moves and 20 otherwise, also ran on the
FZ-1. The owner found its scrolling acceptable. It showed 67 ms a step in Deadwood and a worst drawing time of
22.5 ms. It shows no checksum, so that run doesn't prove its state.

## Rules

1. **Only the simulation task calls the core**, inputs included. The
   display task puts inputs in a queue, and the simulation task applies
   them between frames (`docs/STUB_SPEC.md`, section 2).
2. **The display task never writes core state.** Nothing it does can reach
   the checksum.
3. **The display task owns the screens, sounds and controller.** The system
   lets a task draw only on screens it made. In the first prototype the
   main task had made them: nothing appeared, and no error was reported by
   the drawing code. Seams such as `UIMakeSound` leave a request for the
   display task.
4. **The map is read live.** Each tile is one 16-bit value, so it is never
   half written. A picture can catch a building partly replaced, for one
   picture. The longest steps (`DoPowerScan`, `PTLScan`, `PopDenScan`)
   don't write the map.
5. **Everything else the display shows is copied at the end of each
   frame**: sprites, funds, date, message, demand. These are several values
   that must agree. The copy is small.
6. **Screens that cover the map** (budget, graphs and so on) wait for the
   frame in progress to finish, because the city holds. At worst that is
   the longest step.
7. **Memory is allocated before play starts.** The allocator isn't shared
   between tasks.
8. **Test mode uses one task**, so a script never depends on timing.

The cursor moves at once, whatever the simulation is doing. A tool takes
effect when the current frame ends. The display shows straight away that
the press was taken.

## How often to draw

**For now: 30 pictures a second while the view or cursor moves, 20
otherwise** (2026-12-14; the owner left the choice open). The preview disc
draws this way, and the owner found its scrolling on the FZ-1 acceptable.
Water, traffic and sprites don't need more than 20, and the city runs faster
whenever the player is only watching: at a constant 30, Kobe's five years
take 82 s longer on the FZ-1 than at 20 (484 s against 402 s).

Scrolling at 20 hasn't been judged on the FZ-1. The game's disc
(`platform/play`) has a menu line with four choices, for the owner to decide
by seeing them there (M3).

## The speed problem this found

**M0a's speed test left out a large cost.** It timed `SimFrame` and
`MoveObjects`. The original also steps every animated tile once a frame
(`animateTiles`, `g_ani.c`), and that result is simulation state, so the
port must do it too.

Kobe's first five years, average for each frame, nothing drawn:

| Part | ms |
| --- | --- |
| `SimFrame` and `MoveObjects` | 36.4 |
| `animateTiles` | 39.7 |
| The rest, including the test's own work | 3.1 |
| **Total** | **79.2** |
| What the original's normal speed allows | 25.1 |

(M0a's 24.3 ms average for `SimFrame` and `MoveObjects` is over 50 years.
The first five are heavier.)

So in those years Kobe, the largest bundled city, would run at about a
third of the original's normal speed before anything is drawn, and at about
a quarter with 20 pictures a second. It stays correct and responsive, but
slow.

**It can be improved.** `animateTiles` loads and tests 12,000 tiles one at
a time. A version that tests two at once gave identical results and took
18.4 ms. Total 57.9 ms, or about 43% of normal speed before drawing.

**Done since (2026-12-14):** `animateTiles` in the port takes 13.5 ms in
Kobe and 4.8 ms in Deadwood. `docs/OPTIMIZATIONS.md` has the new figures
and the list of what to do next.

As for any change to ported code, each is its own PR, proven identical by
the function-level comparison and the traces. The line-for-line port comes
first.

Small cities are much lighter in `SimFrame` (7.6 ms for Scenario 1), but
`animateTiles` still looks at all 12,000 tiles, so it matters even more to
them.

## The target for the slowest step

PORT_PLAN (M11) and `docs/M0A_RESULTS.md` leave this target for M2 to set.
The owner's decision, 2026-12-22:

- **No step takes more than 250 ms** on the FZ-1 with nothing drawn, in any
  city and at any speed. The display runs during a step, so this isn't a
  frozen picture. It is the longest a tool waits to take effect, and drawing
  adds a third to two thirds (the tables above).
- **The average step at normal speed fits the original's 25.1 ms**, with the
  map drawn. Until it does, big cities run slower than the original, never
  differently.

A step here is everything a frame does: its phase (`SimFrame`), the sprites
and the animated tiles.

**Neither is met yet.**

- **The slowest step is just over.** The power scan alone took 244 ms on the
  FZ-1, and 245 in Opera over all the 50-year scripts. The animated tiles add
  8 ms on average and 18 at worst on the FZ-1, so the whole step is about 252
  to 262 ms (`platform/testmode/README.md`, "Measured"). That is a sum of
  parts: the whole step hasn't been timed, and nor have the sprites. The
  50-year scripts all run at speed 3.
- **The average is over for Kobe** (`docs/OPTIMIZATIONS.md`).

**Still to measure**, from M0a's list (`docs/M0A_RESULTS.md`, "Not yet
measured"): Kobe at Medium and Slow, and a fire spreading through a dense
city with every sprite active. The game's disc can show both.

## Running the prototype

`container/run.sh make -C spike/timeslice run` builds one disc for each
drawing rate and runs them in Opera, about 4 minutes in all. Add `FAST=1`
for the faster `animateTiles`. The check fails if the final state differs
from the reference's or the screen is blank.

For the FZ-1, the discs are `build/timeslice/rate<R>-<F>.iso`: `R` is the
number of blanks a picture, `F` is 1 for the faster `animateTiles`. They
start by themselves and show their results on screen when done: about 5
minutes for `rate0-0`, 7 for `rate3-0` and 8.5 for `rate2-0`.

- [x] `rate0-0` on the FZ-1, 2026-12-13: MATCH. Run 293,550 ms, `SimFrame`
  and `MoveObjects` 135,208 ms, `animateTiles` 147,033 ms
- [x] `rate3-0` on the FZ-1, 2026-12-14: MATCH. Run 401,811 ms, `SimFrame`
  and `MoveObjects` 184,939 ms, `animateTiles` 201,235 ms
- [x] `rate2-0` on the FZ-1, 2026-12-14: MATCH. Run 484,379 ms, `SimFrame`
  and `MoveObjects` 223,065 ms, `animateTiles` 242,675 ms
- How the scrolling looked in `rate3-0` and `rate2-0` wasn't observed. It is
  to be judged on the live map at M3.

In the photos of `rate0-0` and `rate3-0` the TV's input label covers part of
the word MATCH. Enough shows to tell it from DIFFERENT, the only other result.

With drawing on, the two parts' times include the drawing that interrupted
them.
