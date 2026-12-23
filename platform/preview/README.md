# Preview disc

A city running on the 3DO, with the port's main loop and its moving
sprites. It isn't a milestone. The game's own disc (`platform/play`, M3) has
taken its place for playing. It stays for now for its `bench`, and for its
check of factories in every city (`layout.c`).

    container/run.sh make -C platform/preview          # build/preview/micropolis-preview.iso
    container/run.sh make -C platform/preview check    # in Opera
    container/run.sh make -C platform/preview bench    # times the core, in Opera

| Button | Does |
| --- | --- |
| D-pad | Scrolls. Hold A to go faster |
| L, R | Previous or next of six cities, starting again from the file |
| X (Stop) | Moves the view to the next sprite: a train, helicopter, plane, ship, monster, tornado or explosion |
| P (Play/Pause) | Pauses the city |
| B | What moves the animated tiles: the display's clock at 10 or 20 frames a second, or the city |
| C | Hides or shows the status lines. "Worst" is the slowest picture of the last second |

**Runs:** the whole simulation as the port has it: zones growing and
emptying, demand, traffic, power, pollution, crime, land value, the yearly
budget and tax, the evaluation, disasters (fires, floods, tornadoes,
earthquakes, monsters, plane and ship crashes), the moving sprites, and the
animated tiles.

**Missing:** sound, building, and the windows: the budget, the evaluation,
the graphs and the messages are worked out but not shown. The screen
doesn't shake in an earthquake.

**Differs from the file:** the city always runs at the fastest speed, and
the budget starts automatic. When a city runs out of money, the original
turns the automatic budget off and pauses for the budget window, which
cancels itself if nobody touches it (`micropolis.tcl`, `StartBudgetTimer`).
Here the city resumes at once.

**Speed:** before the main loop, on the FZ-1, with the map drawn 20 times a
second, the status line showed 22 ms a frame in Deadwood and 42 ms in Kobe.
The original's normal speed is 25 ms. In Opera, with the main loop,
`make bench` gives an average frame of 18.4 ms in Deadwood and 29.8 ms in
Kobe. `docs/OPTIMIZATIONS.md` lists what can be made faster. Frames run one
after another, without the spacing in `docs/TIMEBASE.md`.

The city and the display are two tasks, as `docs/TIMESLICE.md` describes.
After each frame the city task copies the sprites that show, and the display
draws that copy. `city.c` stands in for the parts of the game that aren't
ported: loading a city (`loadFile` and `InitWillStuff`) and the loop around a
frame (`sim_loop`). Each frame is the port's `SimFrame` and `MoveObjects`.
It is plain C89 and runs on the PC too. `make check` does three things:

- On the PC it runs `city.c` on the port's functions and on the original's,
  for 8,000 frames in all six cities. The results must be identical. The
  original's interface commands (`Eval`) do nothing there, as `city.c`'s
  stand-ins do, except that a monster's roar draws its speed.
- On the PC it looks for buildings drawn wrong (`layout.c`): every bundled
  city and scenario, 20,000 frames each, with power cuts and fires. It lists
  what the original gets wrong, and fails if our display shows any of it.
- In Opera it runs Deadwood for 640 frames. The state and the picture must be
  the PC's, with two of the four factories in view. So must what every tile
  shows at all 8 animation frames, also with the power the other way round and
  fires added. The status lines must be drawn properly over the map. Then X
  moves the view to a sprite, which must be drawn exactly as
  `tools/m1/render.py` draws it. Then A (on the check's disc only) shows one
  sprite of every type, 32 and 48 pixels, one of them half off the screen,
  and those must be drawn as `render.py` draws them too.

Nothing compares `city.c`'s own steps (loading, and the loop around a frame)
with the original. They were checked by reading.

## Switching cities

A city loaded with L or R starts from where the last one left off, as
loading a city does in the original. `InitWillStuff` reseeds the random
numbers from the generator's own state (`RandomlySeedRand`), so the same
city takes a different path each time, depending on how long the last
one ran. Kobe shows how far apart the paths can go. Loaded first, it keeps
about 140,000 people to the year 3390. Loaded after Deadwood, it fell to
640 people by 3386 on the FZ-1 (2026-12-20). The original does the same:
after Deadwood had run 60, 129, 200 or 300 frames, it collapses to under
1,000 people. After 450 to 800 frames, it drops to about 20,000.

To follow a switch on the PC, give the first city and how many frames it
ran. The check's disc logs the count (`preview: switch after n frames`):

    PC_BEFORE=cities/deadwood.cty PC_BEFORE_FRAMES=129 pc cities/kobe.cty 16000

`pc` and `original` agree on that path, and so does the disc in Opera:
`c8db92fd` at frame 16,000.

## Sprites

`tools/m1/sprites4.py` converts the original's 61 sprite pictures
(`images/obj*.xpm`) to 4-bit coded cels that share one palette. They use 12
colours, and entry 0 of the palette is see-through. Black would be
see-through too, as the cel engine doesn't draw a pixel whose colour comes
out as 0, so it is drawn as blue 1 of 31. `platform/video/spriteview.c`
makes a cel for each sprite on the screen, placed as the original's
`DrawSprite` places it. At most 16 are drawn: past that, more
explosions than the screen can hold would be left out, which only the picture
would show. The cels follow the map's in the same `DrawCels`
call, and only the first loads the palette (`docs/DRAWING.md`, section 3).

Their cost, in Opera, with the view still, in four runs of 500 pictures,
pressing X every 200 frames (`make DRAW_LOG=1`, `2` or `3`; the disc then
logs the time):

| Sprites drawn | On screen | Map and sprites, average | Worst |
| --- | --- | --- | --- |
| None (`DRAW_LOG=2`) | | 12.01 to 12.12 ms | 12.5 ms |
| Deadwood's (`DRAW_LOG=1`) | 0.06 to 0.73 a picture | 12.03 to 12.17 ms | 12.5 ms |
| 16 monsters, the most there can be (`DRAW_LOG=3`) | 16 | 13.31 to 13.43 ms | 13.8 ms |

In play a picture costs at most about 0.04 ms more. The original makes at
most one sprite of each type, besides explosions, so 16 large ones never
show at once. Even then the cost is 1.3 ms, which still leaves the picture
well inside a 60 Hz frame. These are Opera's numbers. The FZ-1 decides.

## Animation on the display's own clock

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
- [x] On the FZ-1, the owner, 2026-12-14: "looked great", at 10 a second

On the FZ-1 the status line showed, with everything drawn:

| Disc, 2026-12-13 and 14 | Deadwood: step, worst drawing | Kobe |
| --- | --- | --- |
| The first preview | 67, 22.5 ms | |
| `animateTiles` made faster | 36, 21.0 ms | 61, 22.5 ms |
| The map and power scans too, and this animation | **22, 21.5 ms** | **42, 22.7 ms** |
