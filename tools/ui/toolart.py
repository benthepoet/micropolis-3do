#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The tools' screen's icons for the 3DO (platform/video/toolview.c): the
original's, without their dotted greys, where mockups.py's tools puts them.

  tools.icons  a byte a pixel, an index into the colours. Each row is padded to
               a whole word. For each tool its icon, and then the one it has
               when it is chosen.
  tools.plut   32 big-endian 16-bit colours, 0RRRRRGGGGGBBBBB.
  toolart.h    for each tool the row it is in, its place on the screen, its
               size, and where in tools.icons it is. And the order they are
               drawn in: some overlap by a pixel.

Standard library only. Usage: toolart.py REF OUTDIR
"""
import os
import struct
import sys

import mockups


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    o, out = mockups.Original(sys.argv[1]), sys.argv[2]
    os.makedirs(out, exist_ok=True)
    plain = {t: (x, y, i) for t, x, y, i in mockups.tool_places(o, None)}
    data, lines, both = b"", [], {}
    for t in plain:
        both[t] = next((x, y, i) for n, x, y, i in mockups.tool_places(o, t)
                       if n == t)
        if both[t][:2] != plain[t][:2] or [len(r) for r in both[t][2]] != [
                len(r) for r in plain[t][2]]:
            sys.exit("toolart.py: tool %d moves when it is chosen" % t)
    colours = sorted({p for d in (plain, both) for _, _, i in d.values()
                      for r in i for p in r})
    if len(colours) > 32:
        sys.exit("toolart.py: %d colours" % len(colours))
    for t in range(len(mockups.ICONS)):
        x, y, icon = plain[t]
        row = next(n for n, r in enumerate(mockups.TOOL_ROWS) if t in r)
        lines.append("    { %d, %d, %d, %d, %d, %d }" % (
            row, x, y, len(icon[0]), len(icon), len(data)))
        for i in (icon, both[t][2]):
            for r in i:
                b = bytes(colours.index(p) for p in r)
                data += b + bytes(-len(b) % 4)
    open(os.path.join(out, "tools.icons"), "wb").write(data)
    open(os.path.join(out, "tools.plut"), "wb").write(
        struct.pack(">32H", *colours + [0] * (32 - len(colours))))
    open(os.path.join(out, "toolart.h"), "w").write(
        "/* By tools/ui/toolart.py. */\n#define TOOL_ART_BYTES %d\n"
        "static const struct { int row, x, y, w, h, at; } tool_art[%d] = {\n"
        "%s\n};\n"
        "static const unsigned char tool_order[%d] = { %s };\n" % (
            len(data), len(lines), ",\n".join(lines), len(plain),
            ", ".join(str(t) for t in plain)))


if __name__ == "__main__":
    main()
