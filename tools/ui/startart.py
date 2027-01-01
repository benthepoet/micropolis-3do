#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The title, the Start screen, its list of cities, the briefings and how a
scenario ends, for the 3DO (platform/video/startview.c), drawn by mockups.py. What changes on them is
left out, or drawn in a way that other colours change (startview.c).

  title.pic, start.pic, load1.pic, load2.pic, brief1.pic to brief8.pic,
  won.pic, lost.pic:
    big-endian words: the width, height, x, y and bits a pixel (4 or 16), then
    16 colours of 16 bits, 0RRRRRGGGGGBBBBB, and then the rows, each padded to
    a whole word. The colours of the lists are LISTS, in that order.
  startart.h
    where the rows are, and what is on them.

Standard library only. Usage: startart.py REF OUTDIR
"""
import os
import struct
import sys

import mockups as m

LISTS = [m.PANEL, m.EDGE, m.WHITE, m.GREY, m.DIM, m.YELLOW, m.BLACK, m.SELECT]


def write(path, rows, x=0, y=0, colours=None):
    """rows of 16-bit colours. colours: the palette to use, or None for as many
    bits as they need."""
    seen = sorted({p for r in rows for p in r})
    if colours is None:
        colours = seen if len(seen) <= 16 else []
    elif not set(seen) <= set(colours):
        sys.exit("startart.py: %s: another colour" % path)
    bits, data = 4 if colours else 16, b""
    for r in rows:
        if bits == 4:
            v = [colours.index(p) for p in r] + [0] * (-len(r) % 8)
            data += bytes(a << 4 | b for a, b in zip(v[::2], v[1::2]))
        else:
            v = list(r) + [0] * (-len(r) % 2)
            data += struct.pack(">%dH" % len(v), *v)
    with open(path, "wb") as f:
        f.write(struct.pack(">5I16H", len(rows[0]), len(rows), x, y, bits,
                            *(colours + [0] * (16 - len(colours)))) + data)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    o, out = m.Original(sys.argv[1]), sys.argv[2]
    os.makedirs(out, exist_ok=True)

    def drawn(f, *args, **kw):
        s = m.Screen()
        f(s, o, *args, **kw)
        return s.px

    write(out + "/title.pic", drawn(m.title))
    whole = drawn(m.start, None, None, None, True)
    plain = drawn(m.start, None, None, None)
    write(out + "/start.pic", whole, colours=LISTS)
    # The way back is only there with a game to go back to. A cel's source
    # starts at a whole word: 8 pixels.
    back = min(x for a, b in zip(whole, plain) for x in range(m.W)
               if a[x] != b[x]) // 8 * 8
    if any(r[x] != m.PANEL for r in plain[210:222] for x in range(back, m.W)):
        sys.exit("startart.py: Back is too close to the button before it")
    pages = (len(m.CITIES) + m.CITY_ROWS - 1) // m.CITY_ROWS
    for i in range(pages):
        write("%s/load%d.pic" % (out, i + 1),
              drawn(m.load, None, i, False), colours=LISTS)
    for n in range(1, 9):
        # The notice alone: what is over a screen of one odd colour.
        s = m.Screen()
        s.fill(0, 0, m.W, m.H, -1)
        w = m.SX1 - m.SX0
        h = m.notice(s, o, n, m.SX0, None, w, (("A", "Start"), ("C", "Back")))
        y = m.SY0 + (m.SY1 - m.SY0 - h) // 2
        write("%s/brief%d.pic" % (out, n),
              [r[m.SX0:m.SX0 + w] for r in s.px[y:y + h]], m.SX0, y)
    for name, f in (("won", m.win_over), ("lost", m.lose_over)):
        # What stays 0 shows the map.
        s = m.Screen()
        f(s, o)
        ys = [y for y, r in enumerate(s.px) if any(r)]
        write("%s/%s.pic" % (out, name),
              [r[m.SX0:m.SX1] for r in s.px[ys[0]:ys[-1] + 1]], m.SX0, ys[0])
        if any(v for r in s.px for v in r[:m.SX0] + r[m.SX1:]):
            sys.exit("startart.py: %s is too wide" % name)
    with open(out + "/startart.h", "w") as f:
        f.write("/* By tools/ui/startart.py. */\n"
                "#define SP_PAGES %d\n#define SP_CITIES %d\n"
                "#define SP_CITY_ROWS %d\n#define SP_BACK_X %d\n"
                "static const unsigned char sp_rows[%d] = { %s };\n"
                "static const unsigned char sp_levels[3] = { %s };\n" % (
                    pages, len(m.CITIES), m.CITY_ROWS, back,
                    len(m.START_ROWS), ", ".join(map(str, m.START_ROWS)),
                    ", ".join(map(str, m.LEVELS))))


if __name__ == "__main__":
    main()
