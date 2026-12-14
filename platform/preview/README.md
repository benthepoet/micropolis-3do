# Preview disc

A city running on the 3DO, with what is ported of the simulation so far.
It isn't a milestone. It goes when M2's main loop and M3's map replace it.

    container/run.sh make -C platform/preview          # build/preview/micropolis-preview.iso
    container/run.sh make -C platform/preview check    # in Opera
    container/run.sh make -C platform/preview bench    # times the core, in Opera
    container/run.sh make -C platform/preview loadtest # the 16-bit load discs, in Opera

| Button | Does |
| --- | --- |
| D-pad | Scrolls. Hold A to go faster |
| L, R | Previous or next of six cities, starting again from the file |
| P (Play/Pause) | Pauses the city |
| B | What moves the animated tiles: the display's clock at 10 or 20 frames a second, or the city |
| C | Hides or shows the status lines |

**Runs:** zones growing and emptying, traffic, power, pollution, crime,
land value, fires, smoke and the other animated tiles.

**Missing:** changing demand (it stays as the city file has it), money,
taxes, messages, disasters, sound, the sprites (trains, ships and so on),
and building. So a city drifts from what the full game would do. With
demand never falling, Deadwood grows from 6,580 people to 24,260 in its
first 640 frames.

**Slow:** the status line showed 37 ms a frame in Deadwood and 70 ms in
Yokohama in Opera, with the map drawn 20 times a second. The original's
normal speed is 25 ms. `docs/OPTIMIZATIONS.md` lists what can be made faster. Frames run one after
another, without the spacing in `docs/TIMEBASE.md`. That comes with M2's main
loop.

The city and the display are two tasks, as `docs/TIMESLICE.md` describes.
`city.c` stands in for the parts of the core that are missing. It is plain
C89 and runs on the PC too. `make check` does three things:

- On the PC it runs `city.c` on the port's functions and on the original's,
  for 8,000 frames in all six cities. The results must be identical.
- On the PC it looks for buildings drawn wrong (`layout.c`): every bundled
  city and scenario, 20,000 frames each, with power cuts and fires. It lists
  what the original gets wrong, and fails if our display shows any of it.
- In Opera it runs Deadwood for 640 frames. The state and the picture must be
  the PC's, and the status lines must be drawn properly over the map.

Nothing compares `city.c`'s own steps (loading, and the order of a frame)
with the original. They were checked by reading.

## Animation on the display's own clock (a trial)

The simulation moves every animated tile one frame a step, as the original
does. Steps here take from a few ms to most of a second, so on screen the
tiles rush, slow down and stop. With the display's own clock
(`platform/video/anim.c`) they move evenly. Only the picture changes: the map
and `animateTiles` are as they were. B switches between the two.

It differs from the original in what it shows: tiles of the same kind move
together, except fires, which are spread out. The small explosion still
follows the simulation.

With the display's clock, factories are also drawn right. The original puts
the wrong smoke tile on them (`docs/BUG_REGISTER.md`, BUG-006). With B set to
the city, the screen shows what the original does.

In Opera, over 500 pictures, the view still, one animated tile watched:

| Moved by | Time between its frames | Drawing, average: Deadwood, Kobe |
| --- | --- | --- |
| The city | 50 ms to 1.1 s (Deadwood), to 0.75 s (Kobe) | 13.0, 13.0 ms |
| Display, 10 a second | 100 ms, always | 13.4, 14.1 ms |
| Display, 20 a second | 50 ms, always | 13.4, 14.2 ms |

Before this, the city's way took 13.5 and 13.6 ms. The loop in `mapview.c` was
tightened, which pays for the new work. The gaps between frames were measured
before the map and power scans were made faster.

- [x] In Opera, the owner, 2026-12-14: the pausing is gone, and 10 a second
  looks good
- [ ] On the FZ-1: how 10 and 20 look against the city's, and the drawing
  times (the owner)

## The 16-bit load discs

They answer whether the FZ-1 gives the right results when the compiler loads
16-bit values with one instruction (`docs/OPTIMIZATIONS.md`, item 1).
`build/preview/loadtest-one.iso` has the option and `loadtest-now.iso` is
built as the port is now. Each runs three cities for 1,280 steps and compares
them with the PC. They start by themselves, draw only their results, and take
about 3 minutes.

- [ ] `loadtest-one` on the FZ-1: ALL MATCH, and the times
- [ ] `loadtest-now` on the FZ-1: the same
