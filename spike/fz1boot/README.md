# spike/fz1boot: M0a boot test ISO

The M0a boot check (PORT_PLAN, "M0a pass/fail criteria"): a devkit-built
ISO that boots on the FZ-1 through the ODE and shows the tile sheet.

```sh
container/build.sh                         # once: image r2 has the disc base files
container/run.sh make -C spike/fz1boot     # build/fz1boot/micropolis-boottest.iso
container/run.sh make -C spike/fz1boot check   # cels match the source pages
```

The build is reproducible: two clean builds give the same ISO, sha256
`13c4f5e13acc52f068ada3ebd1ccc2b1c30a9cb4e8f0ef4e44aaac7abc6306e1`.

## What it shows

The 960 tiles of the original `tiles.xpm`, unchanged, at 1:1 scale, 280
to a page (20 across, 14 down), in tile-number order. Page 1 starts with
dirt, water, trees and roads.

| Control | Action |
| --- | --- |
| D-pad right, or A | Next page |
| D-pad left, or B | Previous page |

The bottom line reads `Tiles first-last  page n/4  frame N`. The frame
count goes up once per displayed frame, so it shows the program is
running and not frozen. If a cel fails to load, the screen turns dark red
and names the file.

## How it's built

- `tilepages.py` (Python, standard library only) cuts `tiles.xpm` into
  four 320x224 PNGs. Colours use the top 8 bits of each XPM channel.
- `3it to-cel --bpp 16` turns each PNG into an uncoded, unpacked 16-bit
  cel. That's 143 KB a page and needs no palette work. Whether the tiles
  fit coded cels with a small PLUT is an M0b question (`tiles.xpm` uses
  14 colours).
- `main.c` is compiled with Norcroft and the devkit's release flags,
  linked against the devkit's Portfolio 2.5 libraries, and stamped with
  `modbin`, as the devkit's own Makefile does, except for `--time`. That
  puts the build time in `LaunchMe`, and `3dt` derives the disc's IDs
  from `LaunchMe`, so it would make every ISO different.
- `make check` converts each cel back with `3it to-png` and requires it to
  match its source page at 5 bits per channel (`celcheck.py`).
- The disc is the devkit's `takeme/` (Portfolio OS, boot code,
  signatures, its default banner and `AppStartup`) plus `LaunchMe` and
  `tiles/`. `3dt pack` makes the ISO.

None of the 3DO files are committed. They come from the pinned image.

## Running it on the FZ-1

1. Copy `build/fz1boot/micropolis-boottest.iso` to the ODE's storage.
2. Pick it in the ODE menu and boot the FZ-1.
3. Expect the devkit's banner screen, then page 1 of the tiles.

Record in the PR: whether it booted, whether the tiles look right (in
colour, not stretched or shifted), whether paging works, and a phone
photo of page 1 if you can.
