#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Make the city map's tiles, 2x2 pixels each.

The original's small maps draw 3 by 3 pixels of a 4x4 tile. At 2 pixels a
tile the whole city fits a 320x240 screen. Each pixel here is the average of
8x8 of the full-size tile's, each channel rounded down, as in the interface
design the owner approved (tools/ui/mockups.py, screen 17).

Reads what tiles4.py wrote in GENDIR and writes beside it:

  tiles2.lr16  960 x 8 bytes: tile n starts at byte n * 8. Four 16-bit
               colours, 0RRRRRGGGGGBBBBB, in the frame buffer's order: top
               left, bottom left, top right, bottom right.

Standard library only. Usage: mini.py GENDIR
"""
import os
import struct
import sys


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    gen = sys.argv[1]
    data = open(os.path.join(gen, "tiles.4bpp"), "rb").read()
    plut = struct.unpack(">16H",
                         open(os.path.join(gen, "tiles.plut"), "rb").read())
    out = b""
    for at in range(0, len(data), 128):
        for x in (0, 4):             # bytes of two pixels, 8 a row
            for y in (0, 8):
                some = [plut[v] for r in range(y, y + 8)
                        for b in data[at + r * 8 + x:at + r * 8 + x + 4]
                        for v in (b >> 4, b & 15)]
                out += struct.pack(">H", sum(
                    sum(c >> k & 31 for c in some) // 64 << k
                    for k in (10, 5, 0)))
    assert len(out) * 16 == len(data)
    open(os.path.join(gen, "tiles2.lr16"), "wb").write(out)


if __name__ == "__main__":
    main()
