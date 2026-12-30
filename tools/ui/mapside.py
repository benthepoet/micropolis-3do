#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The text beside the city map, as a 4-bit coded cel.

Draws it with mockups.py, so it is the approved design's, and writes to
OUTDIR:

  mapside.4bpp  SIDE_H rows of SIDE_W pixels, two a byte, the left one in the
                high nibble.
  mapside.plut  16 big-endian 16-bit colours, 0RRRRRGGGGGBBBBB.

platform/video/citymap.c has the same place and size.
Standard library only. Usage: mapside.py OUTDIR
"""
import os
import struct
import sys

import mockups

SIDE_X, SIDE_Y, SIDE_W, SIDE_H = 264, 20, 32, 128


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    s = mockups.Screen()
    s.fill(0, 0, mockups.W, mockups.H, mockups.PANEL)
    blank = [r[:] for r in s.px]
    mockups.map_side(s, False)
    rows = []
    for y in range(mockups.H):
        inside = SIDE_Y <= y < SIDE_Y + SIDE_H
        cut = s.px[y][SIDE_X:SIDE_X + SIDE_W]
        if inside:
            rows += cut
            s.px[y][SIDE_X:SIDE_X + SIDE_W] = blank[y][SIDE_X:SIDE_X + SIDE_W]
    if s.px != blank:
        sys.exit("mapside.py: some of the text is outside the cel")
    colours = sorted(set(rows))
    if len(colours) > 16:
        sys.exit("mapside.py: %d colours" % len(colours))
    index = [colours.index(c) for c in rows]
    os.makedirs(sys.argv[1], exist_ok=True)
    open(os.path.join(sys.argv[1], "mapside.4bpp"), "wb").write(
        bytes(a << 4 | b for a, b in zip(index[::2], index[1::2])))
    open(os.path.join(sys.argv[1], "mapside.plut"), "wb").write(
        struct.pack(">16H", *colours + [0] * (16 - len(colours))))


if __name__ == "__main__":
    main()
