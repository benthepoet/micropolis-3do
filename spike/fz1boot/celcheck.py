#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Check that a cel holds the same picture as the PNG it came from.

Compares SOURCE.png with BACK.png (the cel converted back with
`3it to-png`) at the 3DO's 5 bits per channel. Exits 1 on any
difference. Standard library only.

Usage: celcheck.py SOURCE.png BACK.png
"""
import struct
import sys
import zlib


def read_png(path):
    data = open(path, "rb").read()
    pos, idat = 8, b""
    while pos < len(data):
        n, = struct.unpack(">I", data[pos:pos + 4])
        kind, body = data[pos + 4:pos + 8], data[pos + 8:pos + 8 + n]
        pos += 12 + n
        if kind == b"IHDR":
            w, h, depth, ctype, _, _, interlace = struct.unpack(">IIBBBBB", body)
            if depth != 8 or ctype not in (2, 6) or interlace:
                sys.exit("%s: only 8-bit RGB/RGBA, non-interlaced" % path)
        elif kind == b"IDAT":
            idat += body
    raw = zlib.decompress(idat)
    bpp = 3 if ctype == 2 else 4
    stride = w * bpp
    rows, prev, o = [], bytes(stride), 0
    for _ in range(h):
        f, line = raw[o], bytearray(raw[o + 1:o + 1 + stride])
        o += 1 + stride
        for x in range(stride):
            a = line[x - bpp] if x >= bpp else 0
            b = prev[x]
            c = prev[x - bpp] if x >= bpp else 0
            if f == 1:
                line[x] = (line[x] + a) & 255
            elif f == 2:
                line[x] = (line[x] + b) & 255
            elif f == 3:
                line[x] = (line[x] + (a + b) // 2) & 255
            elif f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pred = a if pa <= pb and pa <= pc else b if pb <= pc else c
                line[x] = (line[x] + pred) & 255
        prev = bytes(line)
        rows.append([tuple(v >> 3 for v in line[j * bpp:j * bpp + 3])
                     for j in range(w)])
    return w, h, rows


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    w1, h1, a = read_png(sys.argv[1])
    w2, h2, b = read_png(sys.argv[2])
    if (w1, h1) != (w2, h2):
        sys.exit("size differs: %dx%d vs %dx%d" % (w1, h1, w2, h2))
    bad = sum(1 for y in range(h1) for x in range(w1) if a[y][x] != b[y][x])
    print("%s: %dx%d, %d pixels differ at 5 bits" % (sys.argv[2], w1, h1, bad))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
