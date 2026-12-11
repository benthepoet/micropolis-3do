#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Convert the original tile sheet to 4-bit coded cel data for the 3DO.

Reads ref/micropolis-activity/images/tiles.xpm (960 tiles of 16x16, one
16-pixel column, 14 colours) and writes:

  tiles.4bpp  960 x 128 bytes: tile n starts at byte n * 128. Each tile is
              16 rows of 8 bytes, two pixels a byte, the left pixel in the
              high nibble: the layout of a 16x16 coded 4-bit cel with its
              preamble in the CCB.
  tiles.plut  16 big-endian 16-bit entries, 0RRRRRGGGGGBBBBB, one per
              palette index, in the order the colours appear in the XPM.

Colours keep the top 5 bits of each 16-bit XPM channel. render.py uses the
same conversion, so the PC render and the 3DO frame buffer should agree
bit for bit.

Standard library only. Usage: tiles4.py TILES.XPM OUTDIR
"""
import os
import re
import struct
import sys

TILE = 16
NTILES = 960


def read_xpm(path):
    """Return (palette, rows): palette is a list of 16-bit (r, g, b) in XPM
    order, rows are lists of palette indexes."""
    text = open(path, encoding="ascii").read()
    strings = re.findall(r'"((?:[^"\\]|\\.)*)"', text)
    w, h, ncolors, cpp = (int(v) for v in strings[0].split()[:4])
    if (w, h) != (TILE, TILE * NTILES):
        sys.exit("unexpected tile sheet size %dx%d" % (w, h))
    keys = {}
    palette = []
    for line in strings[1:1 + ncolors]:
        fields = line[cpp:].split()
        spec = fields[fields.index("c") + 1]
        if not re.fullmatch(r"#[0-9A-Fa-f]{12}", spec):
            sys.exit("unexpected colour spec %r" % spec)
        keys[line[:cpp]] = len(palette)
        palette.append(tuple(int(spec[1 + 4 * i:5 + 4 * i], 16)
                             for i in range(3)))
    if len(palette) > 16:
        sys.exit("%d colours do not fit a 4-bit cel" % len(palette))
    rows = strings[1 + ncolors:1 + ncolors + h]
    if len(rows) != h or any(len(r) != w * cpp for r in rows):
        sys.exit("pixel rows do not match the XPM header")
    return palette, [[keys[r[x * cpp:(x + 1) * cpp]] for x in range(w)]
                     for r in rows]


def rgb555(c):
    r, g, b = (v >> 11 for v in c)
    return (r << 10) | (g << 5) | b


def pack(rows):
    out = bytearray()
    for row in rows:
        for x in range(0, TILE, 2):
            out.append((row[x] << 4) | row[x + 1])
    return bytes(out)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    palette, rows = read_xpm(sys.argv[1])
    os.makedirs(sys.argv[2], exist_ok=True)
    data = pack(rows)
    assert len(data) == NTILES * 128
    open(os.path.join(sys.argv[2], "tiles.4bpp"), "wb").write(data)
    plut = [rgb555(c) for c in palette] + [0] * (16 - len(palette))
    open(os.path.join(sys.argv[2], "tiles.plut"), "wb").write(
        struct.pack(">16H", *plut))


if __name__ == "__main__":
    main()
