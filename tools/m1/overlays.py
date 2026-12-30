#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The original's special maps, for the checks: what platform/video/overlay.c
must do, written again here. The tile rules, thresholds and colours are read
from the original's source, so a slip there can't be repeated here.

Run as a program, it reads what platform/play/overlaytest.c writes, and
compares all of it.

Standard library only. Usage: overlaytest | overlays.py REF
"""
import os
import re
import sys

NAMES = ("all res com ind power transport density growth traffic pollution "
         "crime land fire police").split()
# mapProcs: the function for each.
DRAW = ("drawAll drawRes drawCom drawInd drawPower drawLilTransMap "
        "drawPopDensity drawRateOfGrowth drawTrafMap drawPolMap drawCrimeMap "
        "drawLandMap drawFireRadius drawPoliceRadius").split()


def rgb15(h):
    return sum(int(h[i:i + 2], 16) >> 3 << s for i, s in
               ((0, 10), (2, 5), (4, 0)))


class Rules:
    def __init__(self, ref):
        def read(name):
            return open(os.path.join(ref, "src", "sim", name),
                        encoding="latin-1").read()

        maps, small, x11 = (read(n) for n in ("g_map.c", "g_smmaps.c",
                                              "w_x.c"))
        self.colour = {n: rgb15(h) for n, h in re.findall(
            r'GETCOLOR\((COLOR_\w+),\s*"#(\w{6})"\)', x11)}
        vals = dict(re.findall(r"#define (VAL_\w+)\s+(\d+)", maps))
        body = re.search(r"valMap\[\] = \{(.*?)\};", maps, re.S).group(1)
        self.colours = [self.colour.get(n.strip()) for n in body.split(",")]
        self.steps = [(int(a), int(vals[v])) for a, v in re.findall(
            r"if \(x < (\d+)\)\s*return\((VAL_\w+)\)", maps)]
        self.most = int(vals["VAL_VERYHIGH"])
        self.vals = {k: int(v) for k, v in vals.items()}
        self.solid = {n: self.colour[c] for n, c in re.findall(
            r"#define (UNPOWERED|POWERED|CONDUCTIVE)\s+(COLOR_\w+)", small)}

        def whole(text, name):
            at = re.search(r"^(?:void )?%s\(SimView \*view\)" % name, text,
                           re.M).start()
            return text[at:text.index("\n}\n", at)]

        # From C to Python: only these four functions, which compare tile
        # numbers and nothing else.
        self.hides = {}
        for name in ("drawRes", "drawCom", "drawInd", "drawLilTransMap"):
            test = re.search(r"if \((.*?)\)\s*tile = 0;", whole(small, name),
                             re.S).group(1)
            test = " ".join(test.replace("&&", " and ")
                            .replace("||", " or ").split())
            assert re.fullmatch(r"[()\s\d<>=]*(?:(?:tile|and|or)[()\s\d<>=]*)+",
                                test), test
            hidden = [eval(test, {"tile": t}) for t in range(960)]
            self.hides[name] = hidden
        # The array of each map with areas, what is added to it, how many
        # tiles an area is wide, and the map it is drawn over.
        self.areas = {}
        for name in DRAW[6:]:
            text = whole(maps, name)
            array = re.search(r"(\w+)\[x\]\[y\]", text).group(1)
            add = re.search(r"GetCI\((\d+) \+", text)
            wide = int(re.search(r"x \* (\d+), y \* \1, \1, \1\)", text)
                       .group(1)) // 3
            over = re.search(r"(draw\w+)\(view\);", text).group(1)
            self.areas[name] = (array, int(add.group(1)) if add else 0, wide,
                                over)

    def tile(self, kind, v):
        """What map value v shows: None for what it does anyway, a tile's
        number, or ("solid", colour)."""
        name = DRAW[kind]
        t = v & 1023
        if t >= 960:
            t -= 960
        if name == "drawPower":
            if t <= 63:
                return None
            if v & 0x400:
                return "solid", self.solid["POWERED" if v & 0x8000
                                           else "UNPOWERED"]
            return ("solid", self.solid["CONDUCTIVE"]) if v & 0x4000 else 0
        if name in self.areas:
            name = self.areas[name][3]
        return 0 if name in self.hides and self.hides[name][t] else None

    def tint_at(self, kind, d, x, y):
        """The colour over the map's tile (x, y), or None. d: refsim's dump."""
        if DRAW[kind] not in self.areas:
            return None
        array, _, wide, _ = self.areas[DRAW[kind]]
        return self.tint(kind, d["%s[%d][%d]" % (array, x // wide, y // wide)])

    def tint(self, kind, z):
        """The colour of an area of value z, or None."""
        z += self.areas[DRAW[kind]][1]
        if DRAW[kind] == "drawRateOfGrowth":
            val = self.vals[
                "VAL_VERYPLUS" if z > 100 else "VAL_PLUS" if z > 20 else
                "VAL_VERYMINUS" if z < -100 else "VAL_MINUS" if z < -20 else
                "VAL_NONE"]
        else:
            val = next((v for limit, v in self.steps if z < limit), self.most)
        return self.colours[val] if val else None


def mix(p, c):
    """An even mix, each channel rounded down (docs/INTERFACE.md)."""
    return sum(((p >> s & 31) + (c >> s & 31)) // 2 << s for s in (10, 5, 0))


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    rules = Rules(sys.argv[1])
    got = [int(line) for line in sys.stdin]
    want = []
    for kind, name in enumerate(DRAW):
        for v in range(65536):
            t = rules.tile(kind, v)
            want.append(-1 if t is None else
                        10000 + t[1] if isinstance(t, tuple) else t)
        for v in range(-400, 401):
            if name not in rules.areas:
                want.append(-1)
                continue
            # Areas of 2x2 tiles are bytes.
            t = rules.tint(kind, v & 255 if rules.areas[name][2] == 2 else v)
            want.append(-1 if t is None else t)
    each = len(want) // len(DRAW)
    wrong = [i for i, (a, b) in enumerate(zip(got, want)) if a != b]
    if wrong or len(got) != len(want):
        i = wrong[0] if wrong else 0
        sys.exit("overlays: %d of %d values differ, the first in %s, number "
                 "%d" % (len(wrong), len(want), NAMES[i // each], i % each))
    print("overlays: %d maps, %d values, all as the original's source says"
          % (len(DRAW), len(want)))


if __name__ == "__main__":
    main()
