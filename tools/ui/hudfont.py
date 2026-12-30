#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The interface's font (font.py) for the 3DO (platform/video/hud.c): for each
character from space to ~, 10 big-endian words: its width, and its 9 rows, the
left pixel in the top bit. A character the font hasn't got is all 0.

Standard library only. Usage: hudfont.py OUTDIR
"""
import os
import struct
import sys

import font


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    out = b""
    for code in range(32, 127):
        rows = font.GLYPHS.get(chr(code), [[]] * font.HEIGHT)
        out += struct.pack(">10I", len(rows[0]), *(
            sum(bit << (31 - i) for i, bit in enumerate(row)) for row in rows))
    os.makedirs(sys.argv[1], exist_ok=True)
    open(os.path.join(sys.argv[1], "hud.font"), "wb").write(out)


if __name__ == "__main__":
    main()
