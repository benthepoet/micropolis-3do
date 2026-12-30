#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""PC render of the M1 map view, for comparison with the 3DO frame buffer.

Draws the 320x240 view of a city file at scroll position (SX, SY) in
pixels (from -16 to 16 past the far edge, black outside the map), from the same tiles.4bpp and tiles.plut the 3DO build uses, with
the original editor's tile rule (g_bigmap.c:121-129, without the unpowered
lightning blink, which is animation and comes in M3):

    if ((tile & LOMASK) >= TILE_COUNT) tile -= TILE_COUNT;
    tile &= LOMASK;

With SPRITES, a file of "type frame x y" lines (the preview's pc writes
them), it draws those sprites over the map, in order, from the
sprites.4bpp, sprites.plut and sprites.h that tools/m1/sprites4.py writes
in GENDIR: entry 0 of the palette is see-through. x and y are the
picture's top left corner in map pixels.

Writes OUT.png (8 bits a channel, each 5-bit value v as v << 3 | v >> 2)
and OUT.rgb555 (240 rows of 320 big-endian 0RRRRRGGGGGBBBBB values, the
3DO frame buffer's pixel format, row by row).

Standard library only. Usage: render.py GENDIR CITY.cty SX SY OUT [SPRITES]
"""
import os
import re
import struct
import sys
import zlib

W, H = 320, 240
WORLD_X, WORLD_Y = 120, 100
LOMASK, TILE_COUNT = 1023, 960
MAP_OFFSET = 3120          # bytes of history before the map in a .cty file
MARGIN = 16                # the view may scroll this far past each edge
# With the HUD, the map comes out from behind its bars (platform/video/bars.h).
PAST_TOP, PAST_BOTTOM = 36, 32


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
            and -PAST_TOP <= sy <= WORLD_Y * 16 - H + PAST_BOTTOM):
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


def render_small(gendir, city, sx, sy):
    """The zoomed-out view, 8 pixels a tile, from small.py's tiles."""
    tiles = open(os.path.join(gendir, "tiles8.4bpp"), "rb").read()
    plut = struct.unpack(">16H", open(os.path.join(gendir, "tiles.plut"),
                                       "rb").read())
    cmap = load_map(city)
    if not (-MARGIN <= sx <= WORLD_X * 8 - W + MARGIN
            and -PAST_TOP <= sy <= WORLD_Y * 8 - H + PAST_BOTTOM):
        sys.exit("scroll position out of range")
    out = [[0] * W for _ in range(H)]
    for py in range(H):
        for px in range(W):
            mx, my = sx + px, sy + py
            if 0 <= mx < WORLD_X * 8 and 0 <= my < WORLD_Y * 8:
                t = tile_number(cmap[mx // 8 * WORLD_Y + my // 8])
                b = tiles[t * 32 + my % 8 * 4 + mx % 8 // 2]
                out[py][px] = plut[b & 15 if mx % 2 else b >> 4]
    return out


def sprite_tables(gendir):
    """Return (size, count, start) from sprites.h: lists by type."""
    text = open(os.path.join(gendir, "sprites.h")).read()

    def table(name):
        body = re.search(r"%s\[[^]]*\](?:\[[^]]*\])? = \{(.*?)\};" % name,
                         text, re.S).group(1)
        rows = re.findall(r"\{([^{}]*)\}", body)
        if rows:
            return [[int(v) for v in r.split(",") if v.strip()] for r in rows]
        return [int(v) for v in body.split(",") if v.strip()]

    return table("sprite_size"), table("sprite_count"), table("sprite_start")


def draw_sprites(rows, gendir, path, sx, sy, small=False):
    """small: small.py's pictures, for the zoomed-out view at sx, sy."""
    data = open(os.path.join(gendir, "sprites8.4bpp" if small else
                             "sprites.4bpp"), "rb").read()
    plut = struct.unpack(">16H", open(os.path.join(gendir, "sprites.plut"),
                                       "rb").read())
    size, count, start = sprite_tables(gendir)
    for line in open(path):
        t, f, x, y = (int(v) for v in line.split())
        if not (1 <= t < len(size) and 1 <= f <= count[t]):
            continue
        n, at = size[t], start[t][f]
        if small:
            n, at, x, y = n // 2, at // 4, x // 2, y // 2
        for py in range(n):
            ry = y - sy + py
            if not 0 <= ry < H:
                continue
            for px in range(n):
                rx = x - sx + px
                if not 0 <= rx < W:
                    continue
                b = data[at + py * (n // 2) + px // 2]
                i = (b >> 4) if px % 2 == 0 else (b & 15)
                if i:
                    rows[ry][rx] = plut[i]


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
    if len(sys.argv) not in (6, 7):
        sys.exit(__doc__)
    sx, sy = int(sys.argv[3]), int(sys.argv[4])
    rows = render(sys.argv[1], sys.argv[2], sx, sy)
    if len(sys.argv) == 7:
        draw_sprites(rows, sys.argv[1], sys.argv[6], sx, sy)
    write_png(sys.argv[5] + ".png", rows)
    open(sys.argv[5] + ".rgb555", "wb").write(
        b"".join(struct.pack(">%dH" % W, *row) for row in rows))


if __name__ == "__main__":
    main()
