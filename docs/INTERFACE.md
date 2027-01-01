# Interface design (M1b)

**Status: proposed.** M1b passes when the owner has seen these screens
on a CRT and approved them. The layout, colours, font and controls here
are the proposal.

The pictures are made by `tools/ui/mockups.py`, at 320x240 and in the
3DO's 15-bit colours, from the original's tiles, icons, strings and
cities. To make them, with the disc that shows them:

```
container/run.sh make -C platform/uimock          # ISO and build/uimock/png/*.png
container/run.sh make -C platform/uimock check    # Opera must match the PC pictures
```

On the disc, R and L (or right and left) change the screen, and C shows
the drawing time.

## Rules every screen follows

- **Safe area:** text stays within x 16 to 295 and y 12 to 223. The
  owner's CRT hides about 6 px at the top, 8 to 10 at the left, 12 at
  the bottom and 18 at the right. The right was first taken to be like
  the left, until the FZ-1 cut off a price that ended at x 303. With the
  present limit nothing is cut off in the owner's photos of the title,
  map, budget and winning screens (2026-12-12). Panels may
  run to the screen's edge; text may not. The renderer stops if text
  leaves the safe area.
- **Font:** `tools/ui/font.py`, drawn for this port. Capitals are 7 px
  high, widths are proportional, and upright strokes are 2 px wide,
  because thin ones fade over composite video.
- **No dotted greys:** pixels that alternate one by one along a row come
  out as rainbows over composite video. The original's tool icons are
  full of them (a black and white checkerboard behind every picture), so
  `smooth()` in `tools/ui/mockups.py` makes those flat grey. The owner
  asked for this on 2026-12-12 after seeing the icons on the FZ-1. Fine
  patterns in colour, such as the park's tree, are left. The map's tiles
  are not changed.
- **Words first:** colour helps, but no meaning depends on colour alone.
- **Original text:** messages, notices, tool names and prices are the
  original's, errors included (BUG-003), except notice 39 (question 6).
  Button hints are new and short.

## Screens

| Picture | Screen |
| --- | --- |
| 00 | Title, shown first; P goes to 01 |
| 01 | Start: new city, load, the 8 scenarios, level |
| 02 | Scenario briefing |
| 03, 04 | Map with the HUD, and with it hidden |
| 05 | Map with a message in the bottom bar |
| 06 | Tools, with the original's 18 icons at full size, dotted greys made flat |
| 07, 08, 09 | Menu, with options, disasters and speed |
| 10 | Budget |
| 11 | Evaluation |
| 12 | Graphs |
| 13, 14 | Notices: a disaster, and winning |
| 15 | Query |
| 16 | Save, when there is not enough space |
| 17 | City map, or any of the original's special maps |
| 18 | Load City (new in M6, for the owner to see) |
| 19 | The question before a disaster (new in M6, for the owner to see) |
| 20 | Losing a scenario (new in M6, for the owner to see). Winning is 14 |

**The special maps** are the original's, 14 of its 15, with its titles
(spelling included). Left out is the last, the dynamic filter, which needs a
panel of sliders and which the original's own menu leaves out too
(`res/wmap.tcl`). On the city map L and R change the map. A goes to the box
and keeps the map as an overlay on both views, and C changes nothing. The
picture is 4 pixels lower than in the approved design, to make room for the
title, and the key to the colours is beside it. The original has a key too,
but none for the power map.

**Coloured areas are a flat, even mix** of the map and the colour (owner,
2026-12-30). The original puts a dot of colour on every other pixel, and such
dots come out as rainbows over composite video. Areas, limits and colours are
the original's.

The funding requests, evaluation figures, save sizes and free space in
the pictures are invented samples. The date, funds, tax rate, demand,
map and graph histories come from the original's `kamakura.cty`.

The title uses the original's own logo, from
`images/background-micropolis.xpm`, over `happisle.cty`. The owner chose
it on 2026-12-12 over a version with the original's blue sky. Its
copyright line is a short form of the notice in the source files. The
full notice and the licence terms still need a screen of their own
("About"), which isn't drawn yet. The city could scroll slowly behind
the logo, but that's not decided and its cost isn't measured.

## Controls on the map

Agreed by the owner on 2026-12-12.

| Button | Does |
| --- | --- |
| D-pad | Moves the cursor; the map scrolls when it nears the edge |
| A | Uses the tool; hold and move to drag |
| B | Opens the tools |
| C | Switches between the normal and the zoomed-out view (M4) |
| L, R | Previous or next tool, without opening the tools |
| X | Hides or shows the HUD |
| P | Opens the menu |

The simulation holds while the menu or any other screen covers the map
(owner, 2026-12-12; `docs/STUB_SPEC.md`, section 2).

**What the pictures don't show about the HUD** (added when it was built, in M5,
for the owner to see):

- "Paused" is in the middle of the bottom bar.
- Loading, and a file that can't be read, are red text in place
  of the tool. Like messages, they show with the HUD hidden too.
- With the HUD, the map scrolls 20 pixels further at the top and 16 at the
  bottom. Otherwise its first and last rows would always be behind the bars.

**The tools' screen**, as built: the D-pad goes along the rows and on to the next
one, and up or down to the nearest icon. L and R do what Left and Right do. The
frame around the chosen icon is whole. In the row of small icons the next one
would cover its side.

**The menu**, as built in M6. These weren't in the approved pictures:

- Before a disaster comes the original's question, in the look of a notice (picture
  19), with "No way!" chosen first. The original asks it in a window.
- Lines that don't work yet are dim and passed over.
- Pause says "On" while the game is paused. The star stays at the speed.
- "Testing" is a tenth line until the game is done. It has what the FZ-1's checks
  need.
- Auto Goto starts off, as in the original, where picture 07 has it on.

**The screens before a game**, as built in M6. These weren't in the approved
pictures:

- "Load City" opens a list of the original's 24 cities, in the Start screen's
  look (picture 18), until M8 adds saves. The original knows them by their
  files' names, so the names shown are ours, such as Medieval Isle for
  `med_isle.cty`. Left and Right turn the page.
- The small map shows the chosen scenario or city. With "Generate New City" and
  "Load City" its frame is empty.
- With a game behind it, the Start screen also has "B Back".
- "Can't read Tokyo", in red under the list, when a file can't be read. A tries
  again.
- The level counts for a new city only. The original gives scenarios the easy
  level, and a city's file has its own.
- B goes back from a briefing too, as C does.

**For later (owner, 2026-12-31): the second row is a bit crammed.** Its seven
icons are 282 pixels wide in a row of 280, so they overlap by a pixel, while the
other rows have 10 to 12 pixels between icons. Road and rail are 56 wide and the
other five 34. Shortening those two to 34 would leave 6 pixels between icons.
Not decided: whether to cut the original's pictures or draw shorter ones. To be
done with M10's polish.

## Cost of the see-through HUD

`spike/hudblend` scrolls Kamakura 4 pixels a frame for 240 frames under
each version and times the drawing. Average and worst, in ms, from the
second FZ-1 run:

| HUD | Opera | FZ-1 (2026-12-12) |
| --- | --- | --- |
| None | 11.7 / 12.0 | 11.9 / 12.2 |
| Solid bars over the whole map | 14.3 / 14.6 | 15.0 / 15.3, missed 1 frame |
| Solid bars, tiles wholly behind them left out | 12.8 / 13.6 | 13.3 / 13.8 |
| 1/4, mixed by the cel engine | 14.2 / 14.6 | **16.7 / 17.6, missed all 240 frames** |
| 1/4, darkened palette | 13.2 / 13.7 | 13.4 / 13.8 |
| 1/4, darkened palette loaded once a row | 13.2 / 13.5 | **13.1 / 13.3** |

**The HUD uses the darkened palette.** On the FZ-1 it costs no more than
solid bars and misses no frames. Loading the palette once a row instead
of once a tile saves 0.3 ms more there, which Opera doesn't show. That
saving is in how the tiles are drawn, so the map should gain from it
with the HUD hidden too (not measured).

**Mixing is too slow on the FZ-1.** It makes the hardware read the
screen back, and Opera charges too little for that.

**The darkened palette** gives the same picture without reading the
screen. All the tiles share one 16-colour palette, so the tiles behind
the bars use a copy with each colour already mixed (a quarter of it plus
the panel colour). A row of tiles that crosses a bar's edge is drawn in
two parts. The text and lines are one packed cel a bar that holds
nothing else, so the engine skips the background. That cel must be
packed again when a figure changes, which these times don't include. The game's
HUD has a small cel for each text instead, which needs no packing
(`platform/video/hud.c`). `platform/play/README.md` has its times.

The check compares both darkened versions with the mixed one at seven
places, including past two corners of the map. They are equal except
that the black past the map's edge is one step of blue (of 31) darker.
Past a corner they cost more, 15.1 ms in Opera, because the black there
needs tinting. That hasn't been timed on the FZ-1.

Whatever the HUD, the map alone takes most of a 16.7 ms frame while
scrolling, and the simulation needs time too. That belongs to the
time-slicing design before M2 (`docs/DRAWING.md`, section 4).

## Questions for the owner

1. Is the font readable on the CRT from where you play? **Yes, "very
   readable"** (owner, 2026-12-12).
2. Do the colours and the dark panels suit the game? **The owner likes
   the design** (2026-12-12).
3. Solid HUD bars, or see-through ones? **1/4 see-through** (owner,
   2026-12-12), drawn with the darkened palette. See "Cost of the
   see-through HUD".
4. With the HUD hidden, should messages still appear? **Yes** (owner,
   2026-12-12): the bottom bar comes back for a message, then hides
   again.
5. Are the controls above right? **Yes** (owner, 2026-12-12).
6. Two notices make no sense on a 3DO: 39 asks players to email a city
   to `micropolis@laptop.org`, and 46 is about an X11 sound server.
   **Reword 39** (owner, 2026-12-12); 46 never needs to appear. Only
   39's second paragraph changes. Proposed: "Few mayors ever get this
   far. Save your city to remember it by." The notice still appears
   when the original's does.
