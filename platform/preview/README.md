# Preview disc

A city running on the 3DO, with what is ported of the simulation so far.
It isn't a milestone. It goes when M2's main loop and M3's map replace it.

    container/run.sh make -C platform/preview          # build/preview/micropolis-preview.iso
    container/run.sh make -C platform/preview check    # in Opera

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
and building. So a city drifts from what the full game would do.

**Slow:** a frame takes 62 ms in Deadwood and 91 ms in Yokohama in Opera,
with the map drawn 20 times a second. The original's normal speed is 25 ms.
`docs/TIMESLICE.md` lists what can be made faster.

The city and the display are two tasks, as `docs/TIMESLICE.md` describes.
`city.c` stands in for the parts of the core that are missing. It is plain
C89 and runs on the PC too. The check runs Deadwood for 640 frames on both:
the state and the picture must be identical.
