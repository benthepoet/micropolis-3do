#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The text around the city map, as coded cels.

Draws it with mockups.py, so it is the design's, and writes to OUTDIR:

  mapside.4bpp   what is beside the map: 4 pictures, one for each of
                 mockups.py's keys to the colours, of SIDE_H rows of SIDE_W
                 pixels, two a byte, the left one in the high nibble.
  mapside.plut   16 big-endian 16-bit colours, 0RRRRRGGGGGBBBBB.
  maptitle.1bpp  the 14 maps' titles, the original's (micropolis.tcl), each
                 TITLE_H rows of TITLE_W pixels, 8 a byte.

platform/video/citymap.c has the same places and sizes.
Standard library only. Usage: mapside.py REF OUTDIR
"""
import os
import struct
import sys

import mockups

SIDE = 264, 20, 32, 204              # x, y, width, height
TITLE = 16, 12, 160, 10


def cut(draw, x, y, w, h):
    """The pixels of what draw draws, which must all be in the cel."""
    s = mockups.Screen()
    s.fill(0, 0, mockups.W, mockups.H, mockups.PANEL)
    blank = [r[:] for r in s.px]
    draw(s)
    pixels = sum((r[x:x + w] for r in s.px[y:y + h]), [])
    for r in s.px[y:y + h]:
        r[x:x + w] = [mockups.PANEL] * w
    if s.px != blank:
        sys.exit("mapside.py: some of the text is outside the cel")
    return pixels


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    o = mockups.Original(sys.argv[1])
    out = sys.argv[2]
    os.makedirs(out, exist_ok=True)

    side = sum((cut(lambda s: mockups.map_side(s, key), *SIDE)
                for key in range(4)), [])
    colours = sorted(set(side))
    if len(colours) > 16:
        sys.exit("mapside.py: %d colours" % len(colours))
    index = [colours.index(c) for c in side]
    open(os.path.join(out, "mapside.4bpp"), "wb").write(
        bytes(a << 4 | b for a, b in zip(index[::2], index[1::2])))
    open(os.path.join(out, "mapside.plut"), "wb").write(
        struct.pack(">16H", *colours + [0] * (16 - len(colours))))

    titles = b""
    for kind in range(len(mockups.MAP_KEYS)):
        bits = [int(c != mockups.PANEL) for c in
                cut(lambda s: mockups.map_title(s, o, kind), *TITLE)]
        titles += bytes(sum(b << (7 - i) for i, b in enumerate(bits[at:at + 8]))
                        for at in range(0, len(bits), 8))
    open(os.path.join(out, "maptitle.1bpp"), "wb").write(titles)


if __name__ == "__main__":
    main()
