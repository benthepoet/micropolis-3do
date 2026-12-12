#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Makes the HUD test's data from the mockups (tools/ui/mockups.py):
  OUT/hud.solid, OUT/hud.glass   the HUD's two bars as 16-bit cel pixels,
                                 the top bar's rows then the bottom's
  OUT/want_*.rgb555              the pictures the 3DO must show
Bit 15 of a pixel picks the blend: 1 draws it as it is, 0 adds a quarter
of the screen's pixel. Which pixels are see-through is found by drawing
the HUD over black and over white: the ones that change.
Usage: hudcel.py REF OUT"""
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
