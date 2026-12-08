#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Cut the original tile sheet into screen pages for the FZ-1 boot test.

Reads ref/micropolis-activity/images/tiles.xpm (960 tiles, each 16x16,
stacked in one 16-pixel-wide column) and writes PNG pages of 20x14 tiles
(320x224 pixels), tile numbers left to right, top to bottom. Tiles past
the last one are black. 3it then turns each PNG into a cel.

Standard library only. Colours are taken as the top 8 bits of each XPM
16-bit channel; 3it reduces them to the 3DO's 5 bits per channel.

Usage: tilepages.py TILES.XPM OUTDIR
"""
import re
import struct
import sys
import zlib

TILE = 16
COLS = 20
ROWS = 14
PER_PAGE = COLS * ROWS


def read_xpm(path):
    text = open(path, encoding="ascii").read()
    strings = re.findall(r'"((?:[^"\\]|\\.)*)"', text)
    w, h, ncolors, cpp = (int(v) for v in strings[0].split()[:4])
    palette = {}
    for line in strings[1:1 + ncolors]:
        key = line[:cpp]
        fields = line[cpp:].split()
        spec = fields[fields.index("c") + 1]
        if not re.fullmatch(r"#[0-9A-Fa-f]{12}", spec):
            sys.exit("unexpected colour spec %r" % spec)
        palette[key] = tuple(int(spec[1 + 4 * i:3 + 4 * i], 16)
                             for i in range(3))
    rows = strings[1 + ncolors:1 + ncolors + h]
    if len(rows) != h or any(len(r) != w * cpp for r in rows):
        sys.exit("pixel rows do not match the XPM header")
    pixels = [[palette[r[x * cpp:(x + 1) * cpp]] for x in range(w)]
              for r in rows]
    return w, h, pixels


def write_png(path, width, height, rows):
    def chunk(kind, data):
        body = kind + data
        return (struct.pack(">I", len(data)) + body
                + struct.pack(">I", zlib.crc32(body) & 0xffffffff))

    raw = b"".join(b"\0" + bytes(c for px in row for c in px) for row in rows)
    png = (b"\x89PNG\r\n\x1a\n"
           + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height,
                                        8, 2, 0, 0, 0))
           + chunk(b"IDAT", zlib.compress(raw, 9))
           + chunk(b"IEND", b""))
    open(path, "wb").write(png)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    w, h, pixels = read_xpm(sys.argv[1])
    if w != TILE or h % TILE:
        sys.exit("expected a %d-pixel-wide column of tiles" % TILE)
    ntiles = h // TILE
    npages = (ntiles + PER_PAGE - 1) // PER_PAGE
    black = (0, 0, 0)
    for page in range(npages):
        out = [[black] * (COLS * TILE) for _ in range(ROWS * TILE)]
        for slot in range(PER_PAGE):
            tile = page * PER_PAGE + slot
            if tile >= ntiles:
                break
            ox = (slot % COLS) * TILE
            oy = (slot // COLS) * TILE
            for y in range(TILE):
                out[oy + y][ox:ox + TILE] = pixels[tile * TILE + y]
        write_png("%s/page%d.png" % (sys.argv[2], page),
                  COLS * TILE, ROWS * TILE, out)
    print("%d tiles, %d pages" % (ntiles, npages))


if __name__ == "__main__":
    main()
