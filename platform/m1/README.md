# platform/m1: M1 static city

M1 (PORT_PLAN, Milestones): a bundled scenario city loads from disc and
scrolls with the D-pad across all 120x100 tiles. No simulation yet.

```sh
container/run.sh make -C platform/m1     # build/m1/micropolis-m1.iso
```

## Controls

| Control | Action |
| --- | --- |
| D-pad | Scroll 4 pixels a frame, up to 16 px past each edge of the map |
| A held with the D-pad | Scroll 16 pixels a frame |
| L / R | Previous / next city |
| X | Jump to the next of the 5 check positions |
| C | Show or hide the status lines |

The view scrolls 16 pixels past each edge of the map, showing black
there, so every edge tile can be brought inside a CRT's overscan (PR #7
measured up to about 12 px hidden on the owner's TV).

The disc has the 8 scenarios and the 24 bundled cities. It starts on
Scenario 1 (Dullsville) at x 800, y 600. The status lines sit inside the
title-safe area (16 px in from the sides and top) and show the city, the
scroll position, and the loaded map's checksum with MATCH or DIFFERENT
against the reference.

## The gate

PORT_PLAN's M1 check has two parts.

**Loaded map equals the reference (canonical checksum).** The checksum
is 32-bit FNV-1a over `Map[x][y]`, x then y, each value as 2 bytes
big-endian. `tools/m1/refmapsum.c` is linked into the headless reference
with `--wrap=DoSimInit`. Both load paths call `DoSimInit` straight after
reading the file (`s_fileio.c:303`, `:466`), so it prints the reference's
map as loaded. `tools/m1/expected.sh` runs it for every city and writes
`expected.h`; the build regenerates it whenever the reference changes.
All 32 reference checksums also equal a hash of the file's map bytes,
since the canonical form is the file's own byte order.

**The frame buffer matches a PC render exactly at 5 scroll positions.**
`tools/m1/render.py` draws the same view on the PC, from the same tile
data, as `OUT.png` and as `OUT.rgb555` in the 3DO frame buffer's pixel
format. The 5 positions, which X steps through, are (-16, -16), (800, 600),
(333, 777), (1616, -16) and (1616, 1376): both ends of each axis, the
middle, and one off the 16-pixel grid. `tools/m1/fbcheck.sh` (`make -C platform/m1 fbcheck`, image r4 or
later) runs the ISO headless in Opera with `tools/emu/oprun` (PR #14),
hides the status lines with C, steps through the positions with X,
saves each screen and compares it with `render.py`'s. On 2026-12-10 all
5 were pixel-identical, with Opera's built-in boot ROM and with a real
FZ-1 BIOS (run locally).

That check found that the cel engine writes black as "near black" (red
1 of 31) unless a cel sets `CCB_NOBLK`, because the display shows a
frame-buffer pixel of exactly 0 as its background colour. The tile cels
set it, so the tiles' black is the original's black.

## How it works

- `tools/m1/tiles4.py` turns `tiles.xpm` (960 tiles, 14 colours) into
  4-bit coded cel pixels (`tiles.4bpp`, 120 KB) and a 16-entry PLUT,
  keeping the top 5 bits of each colour channel. Its pixel packing
  matches 3it's 4-bit coded cels.
- `platform/video/mapview.c` draws the view as a fixed list of 21 x 16
  tile cels, repointed and moved each frame. The CCB values are 3it's
  for a 16x16 coded 4-bit cel. The tile number follows the original
  editor (`g_bigmap.c:121-129`), without the lightning-bolt blink for
  unpowered zones, which is animation (M3).
- `platform/m1/main.c` reads the city file into a display buffer. That
  loader is platform code for M1 only: the core's own loader
  (`s_fileio.c`) is ported in M2's "City file load and save" group,
  under the function-level comparison, and replaces it.

The build is reproducible: two clean builds give the same ISO, sha256
`6bf3e2a9009f24909912e02fa2711dbb6ef967f48e527d2f261f51b0cf64992c`.

## Owner hardware checklist (FZ-1)

- [ ] It boots and shows Dullsville with MATCH.
- [ ] The D-pad scrolls smoothly to all four edges; A scrolls faster.
- [ ] L and R change city, and every city shows MATCH.
- [ ] The tiles look right on the CRT, and the status lines are fully
      visible.
- [ ] Optional: photos at the 5 check positions (X), status hidden (C).
