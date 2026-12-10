#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""PC render of the M1 map view, for comparison with the 3DO frame buffer.

Draws the 320x240 view of a city file at scroll position (SX, SY) in
pixels (from -16 to 16 past the far edge, black outside the map), from the same tiles.4bpp and tiles.plut the 3DO build uses, with
the original editor's tile rule (g_bigmap.c:121-129, without the unpowered
lightning blink, which is animation and comes in M3):

    if ((tile & LOMASK) >= TILE_COUNT) tile -= TILE_COUNT;
    tile &= LOMASK;

Writes OUT.png (8 bits a channel, each 5-bit value v as v << 3 | v >> 2)
and OUT.rgb555 (240 rows of 320 big-endian 0RRRRRGGGGGBBBBB values, the
3DO frame buffer's pixel format, row by row).

Standard library only. Usage: render.py GENDIR CITY.cty SX SY OUT
"""
import os
import struct
import sys
import zlib

W, H = 320, 240
WORLD_X, WORLD_Y = 120, 100
LOMASK, TILE_COUNT = 1023, 960
MAP_OFFSET = 3120          # bytes of history before the map in a .cty file
MARGIN = 16                # the view may scroll this far past each edge


def load_map(path):
    data = open(path, "rb").read()
    if len(data) != 27120:
        sys.exit("%s: not a 27,120-byte city file" % path)
    return struct.unpack(">%dH" % (WORLD_X * WORLD_Y), data[MAP_OFFSET:])


def tile_number(v):
    if (v & LOMASK) >= TILE_COUNT:
        v = (v - TILE_COUNT) & 0xffff
    return v & LOMASK


def render(gendir, city, sx, sy):
    tiles = open(os.path.join(gendir, "tiles.4bpp"), "rb").read()
    plut = struct.unpack(">16H", open(os.path.join(gendir, "tiles.plut"),
                                       "rb").read())
    cmap = load_map(city)
    if not (-MARGIN <= sx <= WORLD_X * 16 - W + MARGIN
            and -MARGIN <= sy <= WORLD_Y * 16 - H + MARGIN):
        sys.exit("scroll position out of range")
    out = []
    for py in range(H):
        my = sy + py
        row = []
        for px in range(W):
            mx = sx + px
            if not (0 <= mx < WORLD_X * 16 and 0 <= my < WORLD_Y * 16):
                row.append(0)          # black past the map's edge
                continue
            t = tile_number(cmap[(mx >> 4) * WORLD_Y + (my >> 4)])
            b = tiles[t * 128 + (my & 15) * 8 + ((mx & 15) >> 1)]
            row.append(plut[(b >> 4) if (mx & 1) == 0 else (b & 15)])
        out.append(row)
    return out


def write_png(path, rows):
    def chunk(kind, data):
        body = kind + data
        return (struct.pack(">I", len(data)) + body
                + struct.pack(">I", zlib.crc32(body) & 0xffffffff))

    def c8(v):
        return (v << 3) | (v >> 2)

    raw = b"".join(
        b"\0" + bytes(c for p in row
                      for c in (c8(p >> 10 & 31), c8(p >> 5 & 31), c8(p & 31)))
        for row in rows)
    open(path, "wb").write(
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def main():
    if len(sys.argv) != 6:
        sys.exit(__doc__)
    rows = render(sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4]))
    write_png(sys.argv[5] + ".png", rows)
    open(sys.argv[5] + ".rgb555", "wb").write(
        b"".join(struct.pack(">%dH" % W, *row) for row in rows))


if __name__ == "__main__":
    main()
