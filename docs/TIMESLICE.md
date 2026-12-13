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

**Not yet run on the FZ-1.** Opera undercharges some memory traffic
(`docs/DRAWING.md`, section 3), so the cost of drawing may be higher there.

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

Proposed: **30 pictures a second while the view or cursor moves, 20
otherwise.** Water, traffic and sprites don't need more, and the city runs
faster whenever the player is only watching. The owner decides this by
seeing it on the FZ-1, when the live map exists (M3).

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

What's left of the gap is for M2's optimisation work. In order of gain:

1. `animateTiles`: the two-at-once version, then larger loads or a list of
   animated tiles.
2. `DoPowerScan`, `MapScan`, `PTLScan`, `PopDenScan` (M0a's task 2).
3. Drawing: fewer tile cels when the view is still.

As for any change to ported code, each is its own PR, proven identical by
the function-level comparison and the traces. The line-for-line port comes
first.

Small cities are much lighter in `SimFrame` (7.6 ms for Scenario 1), but
`animateTiles` still looks at all 12,000 tiles, so it matters even more to
them.

## Running the prototype

`container/run.sh make -C spike/timeslice run` builds one disc for each
drawing rate and runs them in Opera, about 4 minutes in all. Add `FAST=1`
for the faster `animateTiles`. The check fails if the final state differs
from the reference's or the screen is blank.

For the FZ-1, the discs are `build/timeslice/rate<R>-<F>.iso`: `R` is the
number of blanks a picture, `F` is 1 for the faster `animateTiles`. They
start by themselves and show their results on screen when done: about 5
minutes for `rate0-0`, 7 for `rate3-0` and 8.5 for `rate2-0`.

- [ ] `rate0-0` on the FZ-1: MATCH, and the times
- [ ] `rate3-0` on the FZ-1: MATCH, the times, and how the scrolling looks
- [ ] `rate2-0` on the FZ-1: the same
