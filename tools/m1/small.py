#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Make the zoomed-out view's half-size tiles and sprites.

The original has no 8x8 tiles (its own small ones are 4x4), so these are
made from its 16x16 ones. Reads what tiles4.py and sprites4.py wrote in
GENDIR and writes beside it:

  tiles8.4bpp    960 x 32 bytes: tile n starts at byte n * 32, 8 rows of one
                 32-bit word, the left pixel in the high nibble.
  sprites8.4bpp  every sprite picture at half its size, in the same order. A
                 quarter of the bytes, so a picture that starts at byte s of
                 sprites.4bpp starts at s / 4 here.

Both use the full-size palettes: every pixel is one of the original's
colours. Each stands for 2x2 pixels and takes the commonest colour of the
four. If some are equally common, it takes the one nearest the four's average,
and if that doesn't settle it, as between two colours, the brighter: a road's
dashes and a zone's border stay.

That loses lines one pixel wide on plain ground, such as power lines. So in
the tiles of LINES the ground, the tile's commonest colour, shows only where
all four pixels are ground. In RUBBLE it loses ties.

A sprite's pixel is see-through if more than two of its four are.

Standard library only. Usage: small.py GENDIR
"""
import os
import struct
import sys

# Radiation, the power lines, the rail tunnels, the empty commercial zone's
# C, and the reactor's four frames.
LINES = {52, 447, 952, 953, 954, 955, 224, 225} | set(range(208, 221))
RUBBLE = {44, 45, 46, 47}


def unpack(data, width):
    """Rows of palette indexes, width pixels each."""
    flat = [v for b in data for v in (b >> 4, b & 15)]
    return [flat[i:i + width] for i in range(0, len(flat), width)]


def pack(rows):
    return bytes((r[x] << 4) | r[x + 1] for r in rows
                 for x in range(0, len(r), 2))


def choose(four, plut):
    """The commonest of the colours in four, as above."""
    def rgb(i):
        v = plut[i]
        return v >> 10 & 31, v >> 5 & 31, v & 31

    n = len(four)
    total = [sum(rgb(i)[k] for i in four) for k in range(3)]

    def far(i):
        return sum(w * (n * c - t) ** 2
                   for w, c, t in zip((3, 6, 1), rgb(i), total))

    def light(i):
        return sum(w * c for w, c in zip((3, 6, 1), rgb(i)))

    return min(sorted(set(four)),
               key=lambda i: (-four.count(i), far(i), -light(i)))


def halve(rows, pick):
    return [[pick([rows[y][x], rows[y][x + 1],
                   rows[y + 1][x], rows[y + 1][x + 1]])
             for x in range(0, len(rows[0]), 2)]
            for y in range(0, len(rows), 2)]


def small_tile(t, rows, plut):
    flat = [v for r in rows for v in r]
    ground = max(sorted(set(flat)), key=flat.count)

    def pick(four):
        other = [v for v in four if v != ground]
        if other and (t in LINES or (t in RUBBLE and len(other) >= 2)):
            return choose(other, plut)
        return choose(four, plut)

    return halve(rows, pick)


def small_sprite(rows, plut):
    def pick(four):
        drawn = [v for v in four if v]
        return choose(drawn, plut) if len(drawn) >= 2 else 0

    return halve(rows, pick)


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    gen = sys.argv[1]
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    from render import sprite_tables

    def read(name):
        return open(os.path.join(gen, name), "rb").read()

    plut = struct.unpack(">16H", read("tiles.plut"))
    data = read("tiles.4bpp")
    out = b"".join(pack(small_tile(t, unpack(data[t * 128:t * 128 + 128], 16),
                                   plut))
                   for t in range(len(data) // 128))
    assert len(out) * 4 == len(data)
    open(os.path.join(gen, "tiles8.4bpp"), "wb").write(out)

    plut = struct.unpack(">16H", read("sprites.plut"))
    data = read("sprites.4bpp")
    size, count, start = sprite_tables(gen)
    out = b""
    for t in range(1, len(size)):
        n = size[t] * size[t] // 2
        for f in range(1, count[t] + 1):
            at = start[t][f]
            assert at == 4 * len(out)
            out += pack(small_sprite(unpack(data[at:at + n], size[t]), plut))
    assert len(out) * 4 == len(data)
    open(os.path.join(gen, "sprites8.4bpp"), "wb").write(out)


if __name__ == "__main__":
    main()
