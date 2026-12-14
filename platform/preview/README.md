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
C89 and runs on the PC too. `make check` does two things:

- On the PC it runs `city.c` on the port's functions and on the original's,
  for 8,000 frames in all six cities. The results must be identical.
- In Opera it runs Deadwood for 640 frames. The state and the picture must be
  the PC's, and the status lines must be drawn properly over the map.

Nothing compares `city.c`'s own steps (loading, and the order of a frame)
with the original. They were checked by reading.

## The 16-bit load discs

They answer whether the FZ-1 gives the right results when the compiler loads
16-bit values with one instruction (`docs/OPTIMIZATIONS.md`, item 1).
`build/preview/loadtest-one.iso` has the option and `loadtest-now.iso` is
built as the port is now. Each runs three cities for 1,280 steps and compares
them with the PC. They start by themselves, draw only their results, and take
about 3 minutes.

**Shelved (owner, 2026-12-14):** `loadtest-one` didn't load on the FZ-1. The
cause isn't known. `loadtest-now` has no result recorded.
