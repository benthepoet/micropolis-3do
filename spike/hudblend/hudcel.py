#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Makes the HUD test's data from the mockups (tools/ui/mockups.py):
  OUT/hud.solid, OUT/hud.glass   the HUD's two bars as 16-bit cel pixels,
                                 the top bar's rows then the bottom's
  OUT/ink.top, ink.bottom        the bars' text and lines only, as packed
  OUT/ink.plut                   4-bit cels, and their palette
  OUT/tiles.dark                 the tile palette (PLUT) as it looks
                                 behind a 1/4 see-through bar, and
                                 black as it looks there
  OUT/want_*.rgb555              the pictures the 3DO must show
Bit 15 of a pixel picks the blend: 1 draws it as it is, 0 adds a quarter
of the screen's pixel. Which pixels are see-through is found by drawing
the HUD over black and over white: the ones that change.
Usage: hudcel.py REF OUT PLUT"""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                "..", "..", "tools", "ui"))
import mockups as m  # noqa: E402

ROWS = list(range(0, 36)) + list(range(208, 240))
o = m.Original(sys.argv[1])
out = sys.argv[2]
city = o.city("cities/kamakura.cty")


def hud_over(colour, glass):
    s = m.Screen()
    s.fill(0, 0, m.W, m.H, colour)
    m.hud(s, city, o.tools[0][0], o.tools[0][1], glass=glass)
    return s.px


def save(name, rows):
    with open(os.path.join(out, name), "wb") as f:
        for r in rows:
            f.write(struct.pack(">%dH" % len(r), *r))


for name, glass in (("solid", 0), ("glass", 2)):
    a, b = hud_over(0, glass), hud_over(0x7fff, glass)
    save("hud." + name, [[p | (0x8000 if p == q else 0)
                          for p, q in zip(a[y], b[y])] for y in ROWS])
    s = m.Screen()
    m.draw_map(s, o, city, *m.VIEW)
    if name == "solid":
        save("want_none.rgb555", s.px)
    m.hud(s, city, o.tools[0][0], o.tools[0][1], glass=glass)
    save("want_%s.rgb555" % name, s.px)


# ---- the dark palette and the text cels ----

def packed(row):
    """One row of 4-bit pixels, 0 transparent, in the cel engine's packed
    form: a byte holding the row's words - 2, then packets of 2 bits type,
    6 bits count - 1: 0 end, 1 pixels, 2 transparent, 3 one repeated."""
    runs = []
    for v in row:
        if runs and runs[-1][0] == v and runs[-1][1] < 64:
            runs[-1][1] += 1
        else:
            runs.append([v, 1])
    while runs and runs[-1][0] == 0:
        runs.pop()
    bits = ""
    lit = []

    def flush():
        nonlocal bits, lit
        while lit:
            n = lit[:64]
            lit = lit[64:]
            bits += "01" + format(len(n) - 1, "06b")
            bits += "".join(format(v, "04b") for v in n)
    for v, n in runs:
        if v and n < 4:              # a repeat packet takes 12 bits
            lit += [v] * n
            continue
        flush()
        bits += ("11" if v else "10") + format(n - 1, "06b")
        if v:
            bits += format(v, "04b")
    flush()
    bits += "00000000"
    words = max(2, (8 + len(bits) + 31) // 32)
    bits = (format(words - 2, "08b") + bits).ljust(words * 32, "0")
    return int(bits, 2).to_bytes(words * 4, "big")


plut = struct.unpack(">16H", open(sys.argv[3], "rb").read())
s = m.Screen()
for i, c in enumerate(plut):
    s.px[0][i] = c & 0x7fff
s.px[0][16] = 0                      # past the map's edge
s.glass(0, 0, 17, 1, m.PANEL, 2)
save("tiles.dark", [s.px[0][:17]])

a, b = hud_over(0, 2), hud_over(0x7fff, 2)
colours = [0]
for name, ys in (("ink.top", range(0, 36)), ("ink.bottom", range(208, 240))):
    with open(os.path.join(out, name), "wb") as f:
        for y in ys:
            row = []
            for p, q in zip(a[y], b[y]):
                if p != q:
                    row.append(0)
                    continue
                if p not in colours[1:]:
                    colours.append(p)
                row.append(colours.index(p, 1))
            f.write(packed(row))
assert len(colours) <= 16
save("ink.plut", [colours + [0] * (16 - len(colours))])
