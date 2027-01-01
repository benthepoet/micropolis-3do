# platform/play: the game on the 3DO

The game's own program, begun in M3: a living city, with its animated tiles
and moving sprites, at the original's pace. M4 adds the zoomed-out view,
the city map and the overlays, and M5 the cursor, the tools with their screen, and the HUD.
M6 adds the title, the Start screen, the scenarios' briefings,
the menu, and the screens for a scenario that is won or lost.
The other screens, saving and sound come in later milestones.

```sh
container/run.sh make -C platform/play          # build/play/micropolis-play.iso
container/run.sh make -C platform/play check    # in Opera, against the original
```

**Starting.** P leaves the title. On the Start screen Up and Down choose a new
city, the list of the original's 24 cities, or one of the 8 scenarios, and L and
R a new city's level. A goes on: a scenario shows its briefing first. A small map
shows the city that is chosen. The game's menu opens the same screen, with B to
go back to the game.

On the map:

| Button | Does |
| --- | --- |
| D-pad | Moves the cursor a tile. Held, it repeats, and faster after a second. The map scrolls when the cursor nears the edge |
| A | Uses the tool. Hold it and move to drag: roads, rails, wires, or a row of zones |
| L, R | The tool before or after |
| B | Opens the tools' screen. The city holds. There the D-pad, L and R choose a tool, A takes it and B closes |
| C | Switches between the normal view and the zoomed-out one, 40 by 30 tiles. The cursor comes to the middle, as far as the map's edges let it |
| X | Hides or shows the HUD |
| P | Opens and closes the menu. The city holds while it is open |

**The menu** is the approved design's (`docs/INTERFACE.md`, 07 to 09). Up and
Down choose a line and A opens or does it; Right opens it too. C or B goes back,
and P closes the menu. It opens at the line where it was left.

| Line | Does |
| --- | --- |
| Budget, Evaluation, Graph, Save City | Dim, and passed over, until M7 and M8 build their screens |
| Maps | The city map: the whole city on one screen, 2 pixels a tile. It also chooses the overlay for the views |
| Disasters | The original's six, each after its question. "No way!" comes first |
| Options | The original's eight. A changes one |
| Speed | The original's five, and Pause. A new speed doesn't end a pause, as in the original |
| Choose City! | Opens the Start screen |
| Testing | Not the original's. It is for the checks, and goes when the game is done |

Auto Goto, Sound, Messages and Notices are set in the city, but there is nothing
to see or hear of them before M7 and M9. With Animation off, tiles stand still,
and sprites go on.

Beside Testing, Left and Right change these, and the other four lines only show
times:

| Line | Does |
| --- | --- |
| Follow | The next or last kind of sprite there is now. A goes to it, and the view stays with it until you move or build |
| Pictures | How often the screen is drawn while the view moves, and while it doesn't. The owner chooses one (`docs/TIMESLICE.md`) |
| Figures | Three lines under the HUD, for the checks: the last evaluation's population, the average and longest time a frame took (the pictures drawn meanwhile included) and frames a second, and the slowest drawing of the last second |
| Menu, Start, Briefing ms | The longest drawing of each so far. Briefing is the notice of a scenario's end too |
| Map ms | To make the city map's picture, and its longest drawing of everything and of what moves |

On the city map the D-pad moves the yellow box, which is what the view shows.
L and R change the map to another of the special ones. A goes to the box, and
keeps that map as the views' overlay. C goes back to the view and the overlay
as they were. The city holds.

**A scenario ends** by itself: after 30 years for Dullsville, 10 for Bern, Detroit
and Rio, and 5 for the rest. The original's notice comes over the map, and the city
holds. After winning, A closes it and play goes on without an end. After losing, A
leads to the Start screen, and the city is gone. A doesn't count in the first
second, because the player may be building. With Notices off a win shows nothing, as
in the original.

The cursor is a frame around the tiles the tool would use: 1, 3 by 3, 4 by 4 or
6 by 6. It is yellow while A is down.

**The HUD** is the approved design's (`docs/INTERFACE.md`): the date, funds,
city, tax rate and demand at the top, and the tool in hand with its price at the
bottom. The names and prices are the original's, but the park shows the $10 it
costs, not $20 (BUG-003). "Paused" stands between them. What the player must know
comes in red in place of the tool, even with the HUD hidden: loading, a disc that
can't be read. While the HUD is there the view goes 20 pixels
further past the map's top and 16 past its bottom, so that no tile stays behind
it. A red text in the bottom bar does the same at the bottom.

## How it works

| File | What it does |
| --- | --- |
| `main.c` | The two tasks of `docs/TIMESLICE.md`. The city's task runs frames. The display's owns the screens and the controller, draws from the live map, and asks for everything else through a queue. |
| `live.c` | The only file that calls the core while a city runs: starting a place, a frame, the player's requests, and the copy of what the display shows beside the map. |
| `begin.c`, `../video/startview.c` | The title, the Start screen, its list of cities, the briefings and how a scenario ended: the buttons and files, and the drawing. |
| `menu.c`, `../video/menuview.c`, `../video/panels.c` | The menu: its lines and buttons, and the drawing. |
| `../input/cursor.c` | What the buttons mean on the map: where the cursor goes, and the tool, press, drag and release the city is asked for. |
| `../video/bars.c`, `../video/hud.c` | The HUD: what is behind its bars, and what is in them. |
| `../video/chalkview.c` | The chalk's lines. `live.c` lists them (`../video/chalk.h`). |
| `../video/toolview.c`, `../video/text.c` | The tools' screen, and text in the interface's font. |
| `chalktest.c` | The chalk's lines, pixel by pixel, on the PC. |
| `replay.c` | Button presses from a file, for the checks. |
| `pace.c` | When the next frame may run (`docs/TIMEBASE.md`, section 5). |
| `host.c` | Files, memory and strings, from Portfolio. It writes nothing. |

The rest is `core/`, `platform/game/` (the code that the test scripts check)
and `platform/video/`.

- **Requests land between two frames**, where a script's inputs do
  (`docs/STUB_SPEC.md`, section 2). So whatever is played here could be
  written as a script.
- **The controller does what the original's mouse does.** A press, a drag for
  each tile the cursor goes to, and a release: the calls that the original's
  window makes for a mouse going from tile to tile. If the queue were full the
  cursor would wait, so it is never where the city wasn't told. A tool takes
  effect when the frame that is running ends, and works while paused.
- **The core's camera follows the tool, not the view.** The original gives a
  tool a point of its window, so the window is put over the tile first
  (`EditorLook`). That changes no state (`docs/STUB_SPEC.md`, section 7).
- **The chalk draws where the cursor is.** The original's writes 5 pixels left
  of the pointer and 11 under it, at the tip of its picture, while the eraser
  wipes around the pointer itself. So the port points with the tip in the middle
  of the tile, as a player with a mouse would. In the map's first row the tip
  can't get there, and the core has the line 3 pixels lower than it is shown.
- **The chalk's lines** go over the map and its sprites, in both views, and on
  the city map. They are the original's 3 pixels wide, or 2 zoomed out. A slant's rows and a dot
  are as an X server draws them; at the ends and corners of lines there are
  more pixels, up to 3 away, and never fewer. The
  eraser takes a whole line, as the original's does.
  A dot isn't on the city map, as in the original (BUG-028).
- **Not there yet** (M7): the query answers nothing, and no message says why a
  tool wouldn't work.
- **The display only reads the core.** The bolts on unpowered buildings
  follow the core's `flagBlink`. In an earthquake the picture shakes by the
  steps the core drew at random for it. With the view against the
  edge of what it can show, steps past that edge don't show.
- **Tiles move on the display's own clock**, 10 frames a second, and
  factories get their own smoke (`platform/video/anim.c`, BUG-006).
- **The zoomed-out view is one picture, not 1,271 tiles.** It is kept in
  memory, only tiles that changed are put in again, and up to 4 cels show it
  (`platform/video/zoomview.c`). Its tiles are the original's at half their
  size, in the same colours (`tools/m1/small.py`): the original has none of
  8x8. Power lines, a pixel wide, are kept on purpose.
- **The city map is the original's** (`drawAll`, `platform/video/citymap.c`):
  the map's tiles without sprites or bolts. Its 2x2 tiles are averages of the
  full-size ones (`tools/m1/mini.py`), as in the approved design
  (`docs/INTERFACE.md`, screen 17), and the text beside it is that design's.
  The picture is made once, when the map opens and the city is between two
  frames, and again for another map.
- **The overlays are the original's special maps** (`g_smmaps.c`, `g_map.c`,
  `platform/video/overlay.c`), 14 of its 15, by the same rules on the city map
  and both views. The first five after the overall one hide tiles, or show them
  as plain colours (power). The others tint areas of 2x2 or 8x8 tiles, traffic
  over the roads alone. A tint is an even mix, where the original has dots
  (`docs/INTERFACE.md`), and is drawn with a palette already mixed. The views
  show sprites, animation and bolts as always. On the power map a building's
  colour says whether it has power, in place of the bolt.
  The areas are read for every picture, so they change as the simulation
  finishes them.
- **Zooming changes nothing in the city.** The core's editor view keeps the
  normal view's size. An earthquake's steps are halved on the screen only.
- **The options are the city's own**, as in the original: a city's file says
  whether its sound, automatic budget and automatic bulldozing are on.
- **No budget screen yet.** The original opens the budget and waits for the
  player: once a year if the city's budget isn't automatic (Deadwood,
  Medieval Isle), and when a city can't pay. Until M7 builds the screen, the
  disc answers Continue at once.
- **The screens before a game call nothing in the core**
  (`docs/STUB_SPEC.md`, section 5). They are the design's own pictures
  (`tools/ui/startart.py`), with the chosen row and the levels drawn over them in
  other colours. The city's task, which holds meanwhile, reads the disc for them,
  so the buttons never wait for it.
- **A city's file is read whole and checked first**, while the Start screen shows
  its map. The game then starts with that very file. If it can't be read the
  Start screen says so, and A tries again. The city behind it stays.
- **A second city** starts from where the last one left off, as in the
  original (`platform/preview/README.md`, "Switching cities"). The scripts in
  `tests/scripts/m6` compare that (`docs/STUB_SPEC.md`, section 5).

## The check

**The controller** (PORT_PLAN, M5's gate). `inputcheck.py` turns each of the 15
test scripts that use a tool or start another game into button presses: the D-pad to the tile, A down,
along every tile the script's drag crosses, A up. They run through the same
input code and city on the PC. Every line of the result, with the state and the
hash of every call, must be the script's golden trace. That is the same tool
calls in the same order. The scripts have drags, the map's edges, water,
overlaps, no money and lines that join by themselves.

- Two scripts draw with chalk at single pixels, where the cursor can't go. That
  part is moved to whole tiles, and compared with the original doing the same.
- 200 random runs of presses, with drags over the map's edges, are written
  down as mouse events. The original must agree after every frame.
- `cursortest.c` has a city that refuses requests, as a full queue would. What
  it was told must still be a mouse's.

`playcheck.py` runs the same 15 scripts on the disc, in Opera. It also plays
four cities from an empty map with the controller, between them with all 18
tools, two of them zoomed out, and two with A still down at the end. The disc
logs what reached the city and at which frame, and the original does the same
with its mouse. The state, the calls and the picture with its cursor must be
the original's.

**Another game.** Two of the 15 scripts are `games-lost` and `games-won`, which
start games of every kind after one is lost or won. The other three in
`tests/scripts/m6` are left to `platform/runner`: `games-kinds` asks for a city's
file that isn't there, which this disc refuses before the core hears of it, and
`games-budget` and `games-timers` use the budget screen, which M7 builds. One
more run sees that the cursor and the core both have the bulldozer again.

**The rest:**

`playcheck.py` runs the player's disc, with one more file on it that names a
city, a seed and a frame. The original (`refsim`) runs the same as a test
script and writes its state at that frame. Then:

- the 3DO's state hash and call hash must be the original's;
- the 3DO's picture must be, pixel for pixel, the one drawn on the PC from
  the original's state. The script has its own copy of the display's rules,
  made from the original's tables.

The 18 cases have a train, helicopter, plane, ship, monster, tornado and
explosions, the menu's other disasters, pause and two of the speeds, a yearly
budget, bolts, the four kinds of factory with and without power, and two
corners of the map. One shows the figures, whose text is read from the
picture. Four show the menu over the map. The original's own shaking isn't kept
anywhere, so that picture takes it from the 3DO's log; the state hash covers
the random numbers behind it.

Eight more cases are of the zoomed-out view: two corners, the open map, a
train, the monster with its fires, a tornado, an earthquake and the bolts. In
six of them the view jumps about and zooms in and out all through the run,
and then stands still while the animation and the bolts go on. The state and
the calls must still be the original's.

Three cases are of the city map, with the box in two corners and at both
sizes. The whole screen must be what `tools/ui/mockups.py` draws from the
original's map.

`zoomtest.c` checks both views on the PC too, since what they keep from one
picture to the next could be out of date. Over 6,000 pictures a random map
changes, scrolls, animates and blinks, with many fires and factories. Every
pixel must be what looking up each tile afresh gives.

Seven cases are of the overlays. Five show all 14 in turn, on each of the
views, past two corners of the map and on the city map, and then none again, 15
pictures each. In the zoomed-out ones they change all through the run as well. The rules, limits and
colours to compare with are read from the original's source
(`tools/m1/overlays.py`). `overlaytest.c` compares every map value and every
area value with them on the PC, since no city has them all.

`zoomtest.c` changes the overlay and its areas too.

**The screens before a game.** One run goes through the title, every row of the
Start screen, the levels, all 24 cities and the 8 briefings, with and without a
game behind them. Each of its 92 pictures must be exactly the design's. Its last
quick presses see that A counts only for the row it was pressed on.
Nor does A count until the screen it is pressed for has been there for 0.4
seconds, so a double tap on "Another city" doesn't end the city.
`begintest.c` runs the same buttons and files (`begin.c`) on the PC with 120,000
interruptions: the display's task comes in while the city's is reading. What it
draws from must be there, and be the right one. Opera reads too fast for that.

**The menu.** One run goes to every line, beside it and back, asks for each
disaster, and changes every option, speed and testing line. Each of its 108
pictures must be the design's drawing, with the same map around all of them, and
the city must be asked for exactly what was chosen. Another run sets everything
and sends two disasters while the city goes on, and the original does the same at
the same frames: the state and the calls must be equal. A third sees that
Animation stops the tiles. `menutest.c` runs the menu on the PC with a city that
takes its time, which Opera's doesn't: both screens must end up saying what is true.

More runs are of a player: one starts a second new city; one loses Hamburg, and
starts a new city from there; one wins Boston, goes on, and is compared with the
original; one wins it with Notices off; one scrolls, starts Tokyo and sends the monster; one tries
the other buttons; one chooses overlays; four start every city,
scenario and level in turn; one has three bad files; and one has a picture
missing.
`pacetest.c` checks the pace on the PC.

## Measured

In Opera, 2026-12-22. The FZ-1 decides.

| What | Figure |
| --- | --- |
| Map and sprites, view still | 12.3 to 12.8 ms a picture, worst 14.0 (500 at a time, Deadwood, Tokyo and others) |
| The most sprites there can be: 64 of the largest, all on the screen | 18.0 ms a picture, worst 18.9 (the PR #99 review, with a copy of the preview changed to draw 64 with `DRAW_LOG=3`; as it is, it draws 16). Not seen in play: the original makes one of each type, and explosions |
| With the status lines, and one of them redrawn | about 19.5 ms at worst. Two blanks are 33 ms, so no picture is late, even with 64 sprites as well (about 25 ms, added up, not measured) |
| Scrolling | 480 pixels in 2 seconds: full speed |
| Deadwood at Normal | about 34 frames a second, of the original's 40 |

**Deadwood is slower than it must be.** A frame takes 26 ms with the pictures
drawn meanwhile, close to the 25 it may. But the heavy steps come together,
more than 3 frames' worth late, and `docs/STUB_SPEC.md` section 6 forgets the
rest. Tried with 16 frames, a whole round of the simulation's steps: about 37
a second.

**Zoomed out** (Opera, 2026-12-28, map and sprites, 500 pictures at a time):

| What | Average | Worst | Normal view |
| --- | --- | --- | --- |
| Kobe, still | 15.1 ms | 16.4 | 13.5, worst 13.5 |
| Kobe, scrolling fast | 14.4 ms | 17.7 | 13.1, worst 13.6 |
| Deadwood, still | 11.8 ms | 12.1 | 12.3, worst 12.9 |
| The first picture after zooming out in Kobe, when every tile is put in | 32.7 ms, once | | |
| Deadwood in the map's corner, with 64 sprites on the screen | 14.2 ms | 14.7 | |
| Nothing but factories with smoke in view | 24.3 ms | 25.6 | |
| Nothing but fire in view | 27.6 ms | 34.0 | |

The last three are from changed copies of the disc and aren't seen in play:
they are upper limits. A picture of nothing but fire can take a little longer
than the 33 ms there are, though none of the 500 was late.

The first way, looking at every tile every time, took 21.5 ms in Kobe. The two
blanks between pictures, 33 ms, pay for the rest. One picture was late in
each Kobe run: the first one.

**The city map** (Opera, 2026-12-30): 44.7 ms to make the picture, once each
time it opens. Then two pictures of everything, one for each of the two
screens, of up to 15.4 ms. After that nothing is drawn unless the box moves: 5.9 ms a
picture, and one more when it stops. The menu's Map line, beside Testing, shows the last opening's
making, and the longest of each kind of picture, for the FZ-1.
The city holds meanwhile, so none of this is taken from it.
With the overlays, making it takes 80 ms, and 90 to 124 ms for a special map.

**The overlays** (Opera, 2026-12-30, Kobe, map and sprites, 500 pictures at a
time, average and worst):

| Overlay | Normal view | Zoomed out |
| --- | --- | --- |
| None | 13.3, 13.5 ms | 15.4, 16.6 ms |
| Residential | 16.8, 16.9 | 12.8, 13.5 |
| Commercial | 16.8, 16.9 | 12.8, 13.5 |
| Industrial | 16.6, 16.7 | 15.6, 16.8 |
| Power grid | 16.8, 17.0 | 12.7, 13.2 |
| Transportation | 16.8, 16.9 | 12.8, 13.5 |
| Population density | 14.7, 14.9 | 20.7, 21.7 |
| Rate of growth | 15.0, 15.6 | 20.0, 21.0 |
| Traffic density | 16.9, 17.2 | 15.2, 16.6 |
| Pollution | 14.7, 14.9 | 19.5, 20.5 |
| Crime | 14.8, 14.9 | 19.5, 20.2 |
| Land value | 14.8, 14.9 | 18.6, 19.6 |
| Fire coverage | 15.0, 15.1 | 18.7, 19.6 |
| Police coverage | 15.0, 15.1 | 18.7, 19.6 |
| Pollution, scrolling fast | 14.7, 15.2 | 18.6, 21.5 |
| Traffic, in the map's bottom right corner | 15.3, 16.0 | 14.0, 14.5 |
| Pollution, there | 13.9, 14.3 | 17.4, 18.2 |
| No two areas side by side alike, scrolling fast (a changed copy: an upper limit, not seen in play) | 16.1, 16.4 | 25.5, 28.8 |

Without one, both are as before, within 0.3 ms. The two blanks between
pictures, 33 ms, pay for it. None was late, but for the upper limit: up to 8
of 500.

**The cursor** (Opera, 2026-12-30, Kobe, map, sprites and cursor, 500 pictures
at a time): up to 0.3 ms a picture more than without it, in both views, still
and moving. On average 13.1 to 13.4 ms in the normal view and 13.9 to 15.3
zoomed out; worst 13.7 and 16.7. None was late, but for the first after zooming
out, as before.

The whole picture, with the status lines and their fifth row (the tool), before
and after the cursor and that row. This is the display loop's own time `t`, from
before the map to after `DisplayScreen`, with the menu closed, logged from
changed copies of both discs (500 pictures at a time). The disc's "500 maps"
line has only the map, sprites and cursor:

| Kobe | Before: average, worst | After |
| --- | --- | --- |
| Normal view, still | 15.1, 20.6 ms | 15.4, 20.8 ms |
| Normal view, moving | 14.8, 20.6 | 15.1, 20.8 |
| Zoomed out, still | 17.3, 22.1 | 17.7, 23.2 |
| Zoomed out, moving | 15.8, 22.7 | 16.6, 22.6 |

The first picture after zooming out took 35.6 ms, and takes 39.8 now. It is the
only one that is late. The two blanks between pictures, 33 ms, pay for the
rest. The cursor doesn't move alike in both, so the moving ones aren't exactly
the same pictures.

**The HUD**, against the status lines it replaced: the whole picture again, in
Kobe, measured in the same way. "Hidden" is without either.

| Kobe | Before: average, worst | With the HUD | Hidden |
| --- | --- | --- | --- |
| Normal view, still | 15.3, 20.7 ms | 16.4, 19.1 ms | |
| Normal view, moving | 15.1, 20.6 | 16.3, 18.9 | 13.6, 13.8 ms |
| Zoomed out, still | 17.4, 22.3 | 16.6, 19.8 | |
| Zoomed out, moving | 15.8, 21.8 | 17.9, 21.4 | 14.5, 16.3 |
| Pollution, moving | 16.9, 23.0 | 17.7, 20.2 | |
| Pollution, zoomed out, moving | 19.7, 25.8 | 19.9, 21.9 | |

So the HUD costs about 3 ms a picture, and the worst picture is faster than with
the status lines, whose text took longest. The two blanks between pictures,
33 ms, pay for it.

The worst places, moving. Past the corner, the view shows the black beyond two
edges, which is filled twice behind the bars:

| | Before: average, worst | With the HUD |
| --- | --- | --- |
| Kobe, past the top left corner | 14.8, 20.2 ms | 17.8, 20.0 ms |
| The same, zoomed out | 13.5, 19.1 | 14.8, 17.5 |
| Corner, pollution | 16.6, 22.3 | 19.0, 21.2 |
| Corner, pollution, zoomed out | 15.0, 21.2 | 16.8, 18.9 |
| Tokyo, with a monster: 4 to 6 sprites | 14.5, 20.8 | 15.2, 18.4 |
| The same, zoomed out | 15.3, 22.0 | 14.3, 18.5 |

With 64 sprites spread over the screen, the bars included (a changed copy; the
original has no more than a few), the worst picture takes 27.4 ms, zoomed out in
Kobe with pollution and the HUD. None was late.

**The chalk** costs a picture nothing while there is none. A grid of lines 4
tiles apart over the whole map takes 3.4 to 3.7 ms a picture, and 4.0 to 4.9
zoomed out, where the worst picture, Kobe's corner with pollution, took 27 ms.
That comes out of the 33 ms that a picture has, and so out of the city's time.

A step at a slant is a cel of its own, so slants cost more: a screen with every
step there can be, both ways, takes 40 to 70 ms more. Nothing pays for that:
pictures are late, and the city runs slower, until the lines are erased or out of
the screen. It takes over a thousand steps of the cursor to draw, so it was
left. There is room for 800 cels a picture, and for 2,048 strokes on the map.
Lines past that are kept, but aren't drawn in the views,
and each step then takes the city about 10 ms.

The city adds each step of a line in 0.15 ms, and 1 ms when it is the first line.
When the eraser takes a line, the rest are listed anew: 10 ms, once.

**The tools' screen** takes 27 ms to open, on each of the two screens, and 12 ms
for each choice after that. A choice draws the whole panel again, though little
of it changes. Drawing only that would need to know what each of the two screens
shows, and to mend the icons that the old frame touched, and nobody would see a
difference: the city holds, nothing moves, and either way the choice shows with
the next picture.

**The screens before a game** (Opera, 2026-12-31) are drawn whole, on each of the
two screens, when something changes and not otherwise: the title in 8.8 ms, the
Start screen and the list in 9 to 11, and a briefing over its map in 25. A
picture has 33, and no city runs meanwhile. They take 24 KB of video memory for
the small map. While one is open its picture takes up to 38 KB more, and the city
that is chosen 27 KB of main memory. The title's takes 154 KB, before there is a
game.

**Late pictures, corrected.** The figures above this section say that no picture
was late. The count was wrong. The display worked out from the time how many
blanks had passed, and a picture that took close to one blank then waited one
too many, unnoticed. In Kobe that was 22 to 31 of 500 pictures moving in the
normal view, and 68 to 92 zoomed out. The display now counts the blanks
themselves, and so does the count of late pictures: none, in all of the above.

**The end of a scenario** (Opera, 2027-01-01): 26 and 27 ms, once for each of the two
screens, with the map behind it and the dark over it. Its picture takes 24 KB of video
memory while it is there.

**The menu** (Opera, 2027-01-01): 27 to 34 ms for everything, the map behind it
and the dark over it included. The worst is Kobe, zoomed out, with pollution. A step
from line to line takes 7 ms, and 12 at most when more lines come beside one. Each is
drawn twice, once for each screen. Everything is drawn when the menu opens and when
something goes from over the map. The city holds meanwhile, so nothing is late for
it. The darkening mixes with the whole screen, like a briefing's: the FZ-1 has to
show what that takes. The text menu it replaces had 45 KB of video memory, which is
free again.

## On the FZ-1

The figures are in the menu, beside Testing: turn on Figures for a photo of them.

M6's checklist, for the end of a scenario:

1. **Losing:** start Hamburg, choose Super Fast and wait, without building. Its five
   years take a few minutes. Is the notice easy to read, and does it lead to the
   Start screen?
2. **Winning:** the same with Boston, at Normal. Its score is close, so it may be lost
   too. Is the key clear? Does the city go on after A?
3. **The wait** from the last move of the city to the notice, while the disc is read.
4. **The drawing time:** after winning, "Briefing ms" under Testing. It is the longest
   of the briefing and the notice (26 and 27 ms in Opera for the notice).

M6's checklist, for the menu:

1. **Reading it:** is all of it easy to read, the dim lines and "Off" too? Is it
   clear which line is chosen?
2. **Speed:** open and close the menu, and go in and out of Disasters, in Kobe. Does
   it answer at once? Opening it makes the whole map darker by mixing with the
   screen, whose cost the emulator doesn't show. A photo of the lines beside
   Testing after that, please.
3. **A disaster:** is the question right, and hard to answer by mistake?

M6's checklist, for the screens before a game:

1. **The title:** how long from switching on until it shows, and is it sharp and
   whole on the CRT?
2. **The Start screen:** is all of it easy to read? Go down the scenarios: how
   long does each small map take to come, and does the list still answer at once?
3. **The list of cities:** the same. Is it easy to use, and are the names fine?
4. **A briefing**, then A: how long until the city is there?
5. **The drawing times:** after a briefing, open the menu and Testing. Its lines
   have the longest drawing of the title and lists, and of a briefing. A
   photo of them, please: the briefing mixes with the whole screen, whose cost the
   emulator doesn't show.

M5's checklist, for the HUD:

1. **Reading it:** is all of it inside the picture, and easy to read, over a
   dark city and a light one? Can you see the map through the bars?
2. **The demand gauge** at the top right: are the three colours easy to tell
   apart, and is it clear which way each bar goes?
3. **Moving:** scroll in both views with the HUD, and again without it (X). Is
   either less smooth?
4. **The map's top and bottom rows:** can you build there comfortably?

For the tools' screen (B):

1. **The icons:** are they sharp, with no rainbows, and easy to tell apart? Is
   the chosen one clear?
2. **Choosing:** does the D-pad go where you expect? Does the screen open and
   close at once, in Kobe too?

For the chalk (the tool before the eraser):

1. **Lines:** draw across, down and at a slant. Are they easy to see, zoomed out
   too?
2. **The eraser:** on any tile that a line crosses, it takes the whole line.

And for the cursor and the tools (start with a new city: P at the title, then A):

1. **The cursor:** is it easy to see on the CRT, in both views? Does it answer
   at once, and is its speed right, both a step at a time and held down?
2. **Building:** build a small town: power plant, wire, zones, road. Does each
   thing appear without an annoying wait? Then the same in Tokyo or Kobe,
   where a frame takes longer.
3. **Dragging:** drag roads and wires, straight and diagonally, in both views.
   Is any tile missed?

M3's checklist (PORT_PLAN, "Milestones").

1. **The load:** how long does Tokyo take from the menu's Start screen?
2. **The picture:** is everything inside the safe area, and are the colours
   right? Any flicker or tearing while it scrolls, or while it stands still?
3. **Moving things:** in Tokyo, send the monster from the menu, then follow it
   with Follow, beside Testing. The same for the others: train, helicopter,
   ship, plane. In Bern, send a tornado. In Boston, an earthquake: the picture
   shakes for about 3 seconds.
4. **Pictures a second:** scroll with each of Pictures' four choices, beside Testing. Which
   is the slowest that still looks good?
5. **The controller:** do the view and the menu answer at once?
6. **The figures:** photos of them after a minute at Normal in
   Deadwood, Kobe and Tokyo.

M4's, for the zoomed-out view:

1. **Reading it:** in Kobe and Tokyo, press C. Can you tell roads, rails,
   power lines and the kinds of zone apart on the CRT? Any rainbows or
   flicker on the dashed roads?
2. **Zooming:** does C answer at once, both ways, and stay on the same spot?
3. **Moving:** scroll zoomed out, holding the D-pad. Is it smooth?
4. **The figures:** a photo of them after a minute zoomed out in
   Kobe.

And for the city map (P, Up, A):

1. **Reading it:** in Kobe, can you find the rivers, roads and built-up parts?
   Is the text beside it whole, and is the yellow box easy to see?
2. **The box:** does it move at a good speed? Does A go where it was, from the
   normal view and from the zoomed-out one, and does C go back?
3. **The figures:** move the box about, close the map, open the menu again and
   take a photo of Map, beside Testing.

And for the overlays (Maps in the menu, then L and R, and A to keep one):

1. **The tints:** in Kobe, look at traffic, pollution and crime on the city map
   and on both views. Any rainbows or shimmer? Can you tell the four colours
   apart, and still see the city under them?
2. **The titles and the key** on the city map: is all of it inside the picture
   on your TV, and easy to read? The title is near the top edge.
3. **Moving:** scroll zoomed out with pollution on. Is it smooth?
4. **The figures:** a photo of them after a minute like that.
