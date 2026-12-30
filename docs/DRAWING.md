# Drawing on the 3DO: frame time rules

Frame time is precious. At 60 Hz NTSC a display frame is 16.7 ms, and
the simulation needs a share of it too: on the FZ-1, Kobe's
simulation alone takes 24.3 ms of each 25.1 ms step at Fast, on
average, so the sim already needs time-slicing (`docs/M0A_RESULTS.md`,
task 1). Every millisecond the display spends is taken from the sim.
These rules apply to every file under `platform/` that draws, from M1
on.

Sections 1 to 3 and 5 record what M1 measured and how it was fixed.
Some rules are new with this document, set at the owner's request
("frame time is precious", 2026-12-10): every debug screen showing its
drawing time, the 1 ms threshold in section 4, and writing down each
part's share before M2. The 1 ms figure is a starting point, not a
measurement; change it here when the budget work gives a better one.

They come from measurements, mostly M1's (PR #13): the first FZ-1 run
scrolled at half speed with the status lines shown and along the
map's edges, because those frames took longer than 16.7 ms to draw and
missed their vertical blank.

## 1. Measure, every time

- **Every debug and test-mode screen shows its drawing time.** Show
  the worst frame of the last second, timed with `GetUSecTime` (as
  M1's "Draw N ms worst" line does). It is a guide: it times the
  drawing calls, so it would read low if the cel engine were still
  drawing when they return.
- **Measure movement, not just time.** Hold a direction for a fixed
  number of frames in Opera (`tools/emu/oprun --press F:N:right`) and
  read how far the view moved. Full speed is exact, so any dropped
  frame shows. Opera paces the cel engine like the hardware but is
  not authoritative for timing.
- **The FZ-1 decides.** A PR that changes drawing records the Opera
  numbers. The milestone's FZ-1 checklist records the real ones,
  including the worst drawing time while scrolling.
- **Measure the worst case,** not the typical one: the busiest city,
  the map's edges, every overlay shown, the most sprites.

## 2. Never redraw what hasn't changed

- **Text and HUD panels are drawn once into their own bitmap** and
  shown each frame as a single cel. M1's status lines do this: a
  `CreateBitmap` on a VRAM buffer, drawn with `DrawText8`, shown by a
  16-bit cel that reads the bitmap's left/right form (`PRE1_LRFORM`).
  Redraw only the rows that changed, and no more often than the eye
  needs (M1: every 8 frames at most). Drawing about 70 characters of
  text into the screen every frame halved M1's scroll speed.
- **Bitmaps can only have certain widths.** Portfolio refused 288
  ("Illegal bitmap buffer width"), and accepted 320. Make the buffer
  an allowed width and the cel narrower if needed.
- **Keep an even row height** in such bitmaps. In the left/right form
  two rows share each line pair, so a row of even height starting on
  an even line is one contiguous block: it can be cleared with one
  `memset` and redrawn on its own.
- **`DrawText8` with the system font ignores the pen colours.** It
  draws light grey on dark grey (Opera and the FZ-1 agree). Don't rely
  on colour to carry meaning in text drawn this way; use words.

## 3. Fill only what must be filled

- **No full-screen `FillRect` every frame.** Clearing the whole screen
  before drawing the tiles halved M1's scroll speed at the map's edges.
  Fill only the area nothing else will cover (M1: the strip past the
  edge, at most 16 px), and let cels cover the rest.
- **Cover the screen with cels and draw them in one `DrawCels` call**
  over a linked list, rather than many calls. Mark the cels that are
  off the map with `CCB_SKIP` and keep the list; don't rebuild it.
- **Many small tiles: keep one picture and change what changed.** The
  zoomed-out view has up to 1,271 tiles on the screen. They are kept in one
  4-bit picture that wraps, shown by up to 4 cels, and a tile is put in again
  only when it changes (`platform/video/zoomview.c`). Finding out cheaply
  that nothing changed mattered most. Looking at every tile took 21.5 ms a
  picture in Kobe. Comparing two map tiles at a time as one word, and knowing
  beforehand which tiles really move, took 15 (Opera).
- **The map's animation bit doesn't mean that a tile moves.** 1,194 of 1,271
  tiles in a view of Kobe have it. Most of those have one picture only.
- **`FillRect` isn't exact.** In Opera it fills a pixel past the right and
  bottom of its `Rect`, and drops the lowest bit of blue, so beside a cel of the
  same colour there is a faint seam. Where that shows, stretch a one-pixel cel
  instead, in the same list as the rest (`platform/video/citymap.c`).
- **Set `CCB_NOBLK` when a cel must draw true black.** Without it the
  cel engine writes black as "near black" (red 1 of 31), because the
  display shows a frame-buffer pixel of exactly 0 as its background
  colour. Found by M1's frame-buffer check.

- **Don't blend with the screen over large areas.** Two see-through
  bars (320 x 68 in all) that added a quarter of the frame buffer cost
  4.8 ms on the FZ-1, against 3.1 ms for the same bars solid, and
  missed every frame. Opera showed no difference. Draw what's behind
  with a darkened palette instead: 1.2 to 1.5 ms, text included
  (`docs/INTERFACE.md`, PR #27).
  The overlays are drawn this way as well, with six tinted palettes.
- **Keep a rare case out of a tile loop.** One more test for each of the normal
  view's 336 tiles, for an overlay that wasn't on, cost 1.2 ms a picture in
  Opera: the compiler ran out of registers. A second pass, only when there is an
  overlay, costs nothing without one (`platform/video/mapview.c`, `lay_over`).
- **Load a shared palette once a row, not once a cel.** Leaving
  `CCB_LDPLUT` off the tiles that reuse the palette before them saved
  about 0.3 ms a frame on the FZ-1. Opera doesn't show it (PR #27).

## 4. Budget the frame

- **Know where the 16.7 ms goes.** Before M2's time-slicing design is
  done, and again at each milestone, write down each part's measured
  share: map cels, overlays, sprites, HUD, the sim's slice. The
  time-slicing design (M0a task 1) takes its sim budget from what the
  display leaves.
- **Any drawing change that costs more than about 1 ms in the worst
  case says so in its PR,** with the Opera numbers, and says what
  pays for it.
- **What happens when a frame is missed is a design decision,** not an
  accident. Scrolling one step per drawn frame (M1) slows down when
  frames drop, as the FZ-1 showed. The other choice is to move by the
  number of vertical blanks that passed, which should keep the speed
  but is expected to look less smooth when frames drop (not yet
  tried). Proposed: decide it with the owner when the real map view is
  built (M4 or earlier). Sim frames are separate: they come from a fixed
  counter and are never skipped or repeated because of display timing
  (PORT_PLAN, Timing).

## 5. Check the picture as well as the time

A faster drawing path must draw the same picture. M1's frame-buffer
check (`make -C platform/m1 fbcheck`, in CI) compares the screen with a
PC render pixel for pixel, and checks the status overlay's placement
and transparency. Every new drawing path gets the same kind of check,
in CI, in the PR that adds it.
