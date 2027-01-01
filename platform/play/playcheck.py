#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The game's disc in Opera, against the original (platform/play/README.md).

For each case in CASES the disc runs a city to a frame and stops. Beside it
the original (refsim) runs the same thing as a test script, and writes its
state at that frame. Then:

- the 3DO's state hash and call hash must be the original's;
- the 3DO's picture must be the one drawn here from the original's state:
  its map, sprites and blinking. The rules for what the display shows
  differently (animation on its own clock, the factories' smoke) are written
  again here from the original's tables, not taken from anim.c.

The city map is compared with the approved design's own drawing of it
(tools/ui/mockups.py).

The overlays are in turn on both views and on the city map, 15 pictures from
one run: the last is without one again. Their rules and colours come from the original's source
(tools/m1/overlays.py).

The earthquake's shake is random steps that the original keeps nowhere, so
the picture takes them from the 3DO's log. The state hash covers the random
numbers they came from.

The HUD is compared with the approved design's drawing of it, too, over the
city's own figures: both views, every overlay, past the map's corners, and with
a sprite that a bar's edge crosses.

The tools' screen is compared with the design's in the same way, and with each
of the 18 tools chosen.

The chalk's lines are worked out from the mouse's events, by the original's
rules, and drawn over the picture.

Two cases also show the figures and the menu. Outside their box the
picture must still be the same, and each character in it must be the right
one. The font is the 3DO's, so it isn't known here: every character must look
the same wherever it is, and unlike every other.

The zoomed-out view has the same check, with a PC renderer of its own. In
some of its cases the view has moved and zoomed all through the run, so the
state shows that this changes nothing in the city, and the picture that the
view is right after it.

Then the disc as the player has it. The title, the Start screen, its list of
cities and the briefings are the design's in every state. The view scrolls,
Tokyo starts, the menu sends the monster, and the game keeps the original's
pace. The rest of the buttons and the menu do what they should. Every place
starts in turn. And with a city's file gone or cut short, the Start screen says
so and the game goes on.

Run from the root of the tree. Usage: playcheck.py OPERA_CORE
"""
import concurrent.futures
import os
import re
import shutil
import struct
import subprocess
import sys

sys.path[:0] = ["tools/m1", "tools/ui"]
import inputcheck  # noqa: E402
import mockups  # noqa: E402
import overlays  # noqa: E402
import render  # noqa: E402

REF = "ref/micropolis-activity"
OUT = "build/play"
WORK = OUT + "/check"
REFSIM = ["build/ref-gcc-O0/refsim", "-H", REF, "-T",
          "ref/patches/headless/headless.tcl"]
DISASTERS = inputcheck.DISASTERS
WORLD_Y = 100

# name, place, seed, frame, tick, events, view. An event is a script's, at a
# frame. The view is a position, or a sprite type to put in the middle.
MONSTER = [(100, "disaster monster")]
CASES = [
    ("deadwood", "deadwood.cty", 1, 640, 3, [], (1552, 992)),
    ("tokyo-copter", 5, 3, 200, 6, MONSTER, 2),
    ("kobe-corner", "kobe.cty", 7, 333, 0, [], (-16, -16)),
    ("yokohama-train", "yokohama.cty", 5, 900, 1, [], 1),
    ("tokyo-monster", 5, 3, 200, 2, MONSTER, 5),
    # All four factories with power, and three of them without (FACTORIES).
    ("kobe-factories", "kobe.cty", 7, 333, 6, [], (0, 1056)),
    ("tokyo-factories", 5, 3, 200, 3, MONSTER, (768, 736)),
    ("tokyo-ship", 5, 3, 200, 0, MONSTER, 4),
    ("tokyo-plane", 5, 3, 150, 6, MONSTER, 3),
    ("bern-tornado", 4, 4, 200, 7, [(100, "disaster tornado")], 6),
    ("boston-quake", 7, 6, 130, 4, [(100, "disaster earthquake")], (800, 680)),
    ("hamburg-bombs", 3, 8, 90, 1, [], 7),
    # Without power, and the bolts showing: flagBlink is -1 at both frames.
    ("hamburg-dark", 3, 8, 300, 5, [], (400, 320)),
    ("tokyo-dark", 5, 3, 250, 3, MONSTER, (640, 640)),
    # Deadwood's file has the sound and the automatic budget off, so its
    # monster roars unheard and its budget opens by the 768th frame.
    ("deadwood-monster", "deadwood.cty", 6, 900, 2, MONSTER, (1600, 1200)),
    ("medisle-menu", "med_isle.cty", 3, 300, 4, [
        (20, "priority 4"), (50, "pause"), (50, "resume"),
        (60, "disaster fire"), (90, "disaster flood"),
        (120, "priority 1"), (150, "disaster meltdown")], (1200, 976)),
    ("happisle-status", "happisle.cty", 4, 1700, 0, [(1650, "pause"),
                                                    (1650, "resume")],
     (416, 912)),
    ("wetcity-edge", "wetcity.cty", 9, 500, 5, [], (1616, 1376)),
    # Zoomed out (ZOOM), where a view is in that view's pixels.
    ("kobe-out", "kobe.cty", 7, 333, 6, [], (-16, -16)),
    ("deadwood-out", "deadwood.cty", 1, 640, 3, [], (333, 211)),
    ("wetcity-out", "wetcity.cty", 9, 500, 5, [], (656, 576)),
    ("yokohama-out", "yokohama.cty", 5, 900, 1, [], 1),
    ("tokyo-out", 5, 3, 200, 2, MONSTER, 5),
    ("tokyo-out-dark", 5, 3, 250, 3, MONSTER, (321, 322)),
    ("bern-out", 4, 4, 200, 7, [(100, "disaster tornado")], 6),
    ("boston-out-quake", 7, 6, 130, 4, [(100, "disaster earthquake")],
     (400, 340)),
    # The city map, with the view in two corners, and zoomed out. Tokyo's
    # monster has left rubble and fires.
    ("kobe-map", "kobe.cty", 7, 333, 6, [], (-16, -16)),
    ("wetcity-map", "wetcity.cty", 9, 500, 5, [], (1616, 1376)),
    ("tokyo-map-out", 5, 3, 250, 3, MONSTER, (321, 322)),
    # Every overlay in turn (OVERLAY), and one that stays from the start.
    ("tokyo-overlays", 5, 3, 250, 3, MONSTER, (665, 587)),
    ("happisle-out-overlays", "happisle.cty", 4, 1700, 0, [], (405, 403)),
    ("kobe-map-overlays", "kobe.cty", 7, 333, 6, [], (400, 500)),
    ("happisle-growth", "happisle.cty", 4, 1700, 0, [], (1245, 421)),
    # Past two corners of the map (EDGES).
    ("tokyo-first-overlays", 5, 3, 200, 2, MONSTER, (-16, -16)),
    ("tokyo-last-overlays", 5, 3, 200, 2, MONSTER, (1616, 1376)),
    ("deadwood-out-power", "deadwood.cty", 1, 640, 3, [], (656, 211)),
    # The HUD, further past the corners than without it. A view of three
    # numbers has a sprite's middle at that row of the screen: a bar's edge.
    ("kobe-hud", "kobe.cty", 7, 333, 6, [], (-16, -36)),
    ("wetcity-hud", "wetcity.cty", 9, 500, 5, [], (1616, 1392)),
    ("medisle-hud", "med_isle.cty", 3, 300, 4, [], (1200, 976)),
    ("tokyo-hud-monster", 5, 3, 200, 2, MONSTER, (5, 160, 34)),
    ("yokohama-hud-train", "yokohama.cty", 5, 900, 1, [], (1, 100, 210)),
    ("tokyo-hud-overlays", 5, 3, 250, 3, MONSTER, (665, 587)),
    ("kobe-out-hud", "kobe.cty", 7, 333, 6, [], (-16, -36)),
    ("wetcity-out-hud", "wetcity.cty", 9, 500, 5, [], (656, 592)),
    ("tokyo-out-hud", 5, 3, 200, 2, MONSTER, (5, 160, 210)),
    ("happisle-out-hud-all", "happisle.cty", 4, 1700, 0, [], (405, 403)),
    # The tools' screen (PICK), with the map around it.
    ("kobe-tools", "kobe.cty", 7, 333, 6, [], (700, 900)),
    ("tokyo-out-tools", 5, 3, 250, 3, MONSTER, (321, 322)),
    # The menu (PICK), with the map behind it, its bolts and sprites too.
    ("tokyo-out-menu", 5, 3, 250, 3, MONSTER, (321, 322)),
    ("tokyo-question-menu", 5, 3, 200, 2, MONSTER, (5, 160, 180)),
    ("deadwood-menu", "deadwood.cty", 1, 640, 3, [], (1552, 992)),
]
# 1: the zoomed-out view. 2: the same, after moving and zooming all through
# the run (main.c, wander).
ZOOM = {"kobe-out": 2, "deadwood-out": 2, "wetcity-out": 2, "yokohama-out": 2,
        "tokyo-out": 2, "tokyo-out-dark": 2, "bern-out": 1,
        "boston-out-quake": 1, "tokyo-map-out": 1, "happisle-out-overlays": 2,
        "deadwood-out-power": 2, "kobe-out-hud": 2, "wetcity-out-hud": 2,
        "tokyo-out-hud": 1, "tokyo-out-tools": 1, "happisle-out-hud-all": 2,
        "tokyo-out-menu": 1}
RULES = overlays.Rules(REF)
KINDS = len(overlays.NAMES)
OVERLAY = {"tokyo-overlays": KINDS, "happisle-out-overlays": KINDS,
           "kobe-map-overlays": KINDS, "tokyo-first-overlays": KINDS,
           "tokyo-last-overlays": KINDS, "tokyo-hud-overlays": KINDS,
           "happisle-out-hud-all": KINDS,
           "happisle-growth": overlays.NAMES.index("growth"),
           "deadwood-out-power": overlays.NAMES.index("power")}
# What has nothing to show in a corner. The other corner has it.
EDGES = {"tokyo-first-overlays": ["land"],
         "tokyo-last-overlays": ["growth", "fire", "police"]}
TOUR = 120                          # main.c's: blanks for each in turn

# Centre tiles, and whether each has power, that must be in the picture.
FACTORIES = {
    "kobe-factories": {(643, 1), (652, 1), (679, 1), (688, 1)},
    "tokyo-factories": {(643, 0), (652, 0), (688, 0), (643, 1), (688, 1)},
}
STATUS, MENU, MAP, HUD, PICKING = 1, 2, 3, 5, 6
# A tool, or what menu.h's mn_show takes: a line of the menu, 10 more for what
# is beside it, or 20 and a disaster's question.
PICK = {"kobe-tools": 3, "tokyo-out-tools": 16, "medisle-menu": 16,
        "tokyo-out-menu": 14, "tokyo-question-menu": 23, "deadwood-menu": 15}
OVER = {"happisle-status": STATUS, "kobe-map": MAP,
        "wetcity-map": MAP, "tokyo-map-out": MAP, "kobe-map-overlays": MAP}
OVER.update((c[0], HUD) for c in CASES if "-hud" in c[0])
OVER.update((name, MENU if "-menu" in name else PICKING) for name in PICK)
# How much further the view goes past the map's top and bottom with the HUD.
UP, DOWN = 20, 16
ORIGINAL = mockups.Original(REF)
# The park costs $10. The original says $20 (BUG-003).
TOOLS = [(t, "$10" if t == "Park" else p) for t, p in ORIGINAL.tools]
SPRITES = ["train", "helicopter", "airplane", "ship", "monster", "tornado",
           "explosion", "bus"]
DOZER = 7
MONTHS = "Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec".split()


places = inputcheck.places


class Menu:
    """The menu as the player finds it: the design's, and what the buttons
    do there, written again here."""
    LINES = mockups.MENU + ("Testing",)
    DIM = {"Budget", "Evaluation", "Graph", "Save City"}
    TESTS = ("Follow", "Pictures", "Figures", "Menu ms", "Start ms",
             "Briefing ms", "Map ms")
    CHOICES = {"Disasters": mockups.DISASTERS,
               "Options": tuple(o for o, _ in mockups.OPTIONS),
               "Speed": mockups.SPEEDS, "Testing": TESTS[:3]}

    def __init__(self, entry="Maps"):
        self.entry = entry

    @staticmethod
    def way(lines, was, want, out=()):
        """The shortest way up or down, round the ends."""
        lines = [v for v in lines if v not in out]
        by = (lines.index(want) - lines.index(was)) % len(lines)
        back = len(lines) - by
        return ["down"] * by if by <= back else ["up"] * back

    def to(self, entry, item=None):
        """The buttons from the map to a line, and to one beside it, and A."""
        keys = ["p"] + self.way(self.LINES, self.entry, entry, self.DIM)
        self.entry = entry
        keys.append("a")
        if item:
            lines = self.CHOICES[entry]
            keys += self.way(lines, lines[0], item) + ["a"]
        if entry == "Disasters" and item:
            keys += ["down", "a"]    # I guess so.
        return keys

    @staticmethod
    def draw(s, entry, beside=False, at=0, asking=False, yes=0, options=(),
             priority=2, paused=False, tests=("", "", "")):
        """tests: what is beside the first of them. The times aren't drawn."""
        if asking:
            mockups.question_over(s, ORIGINAL, at, yes)
            return
        items = ()
        if beside:
            items = {
                "Disasters": [(t, 0, "") for t in mockups.DISASTERS],
                "Options": [(t, on, "On" if on else "Off") for (t, _), on in
                            zip(mockups.OPTIONS, options)],
                "Speed": [(t, 1, "*" if i == 4 - priority else
                           "On" if t == "Pause" and paused else "")
                          for i, t in enumerate(mockups.SPEEDS)],
                "Testing": [(t, v != "Off", v) for t, v in
                            zip(Menu.TESTS, tuple(tests) + ("",) * 4)],
            }[entry]
        mockups.menu_over(s, Menu.LINES.index(entry), items, at, Menu.LINES,
                          Menu.DIM)


def request(event):
    """The event as live.h's kind and argument."""
    word, _, arg = event.partition(" ")
    if word == "disaster":
        return 4, DISASTERS.index(arg)
    if word == "priority":
        return 2, int(arg)
    return 3, {"pause": 1, "resume": 0}[word]


def options(place):
    """The options a place starts with: a city's file has three of them
    (s_fileio.c, loadFile). A scenario's file has them too, but the original
    doesn't read them (LoadScenario)."""
    budget = bulldoze = sound = 1
    if isinstance(place, str):
        data = open("%s/cities/%s" % (REF, place), "rb").read()
        misc = struct.unpack(">120h", data[6 * 480:6 * 480 + 240])
        bulldoze, budget, sound = misc[52], misc[53], misc[55]
    return (("autobudget", budget), ("autogoto", 0),
            ("autobulldoze", bulldoze), ("disasters", 1), ("sound", sound),
            ("animation", 1), ("messages", 1), ("notices", 1))


def run(cmd, **kw):
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                       **kw)
    return r.returncode, r.stdout.decode("latin-1")


# ---- the original ---------------------------------------------------------

def original(name, place, seed, frame, events):
    """Runs refsim to the frame. Returns (state, calls, dump)."""
    start = ("city " + place) if isinstance(place, str) else (
        "scenario %d" % place) if place else "generate 1"
    lines = ["micropolis-script 1", "name " + name, "start " + start,
             "seed %d" % seed, "frames %d" % (frame + 1), "every 1",
             "priority 2", "speed 3"]
    lines += ["option %s %d" % o for o in options(place)]
    lines.append("answer budget continue")
    lines += ["@%d %s" % e for e in events]
    script, dump = "%s/%s.mps" % (WORK, name), "%s/%s.dump" % (WORK, name)
    open(script, "w").write("\n".join(lines) + "\n")
    code, text = run(REFSIM + ["-r", script, "-D", str(frame), "-O", dump])
    m = re.search(r"^F %d \S+ \S+ (\w+) (\w+)$" % frame, text, re.M)
    if code or not m:
        sys.exit("%s: refsim: %s" % (name, text[-300:]))
    values = {}
    for line in open(dump):
        if line[0] != "#":
            k, v = line.split()
            values[k] = int(v)
    return m.group(1), m.group(2), values


def sprites(d):
    out = []
    for i in range(d["sprites"]):
        s = {k: d["sprite[%d].%s" % (i, k)]
             for k in ("type", "frame", "x", "y", "x_offset", "y_offset")}
        if s["frame"]:
            out.append((s["type"], s["frame"], s["x"] + s["x_offset"],
                        s["y"] + s["y_offset"]))
    return out


# ---- what the display shows -------------------------------------------------

def ani_tile():
    text = open(REF + "/src/sim/headers/animtab.h").read()
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    text = re.sub(r"^#if 0$.*?^#e(?:lse|ndif)$", "", text, flags=re.S | re.M)
    text = re.sub(r"^#.*$", "", text, flags=re.M)
    body = text[text.index("{") + 1:text.index("}")]
    table = [int(v, 0) for v in body.replace(",", " ").split()]
    assert len(table) == 956         # C makes the other 68 zero
    return table + [0] * (1024 - len(table))


def loops(table):
    """tile -> its loop, from the lowest tile on. No entry: not in a loop."""
    out = {}
    for t in range(len(table)):
        loop, at = [t], table[t]
        while at != t and len(loop) <= 8:
            loop.append(at)
            at = table[at]
        if at == t:
            i = loop.index(min(loop))
            out[t] = loop[i:] + loop[:i]
    return out


# s_zone.c, SetSmoke: a factory's centre and, for each of its two chimneys,
# the place (SmX1 and the rest), the tile without smoke (the factory's 3 by 3
# tiles are in rows from centre - 4), and the smoke's first tile.
def chimneys():
    out = {}
    for centre, spots in (
            (643, ((1, -1, 884), (1, 0, 888))),
            (652, ((0, -1, 892), (1, -1, 896))),
            (679, ((0, -1, 900), (1, -1, 904))),
            (688, ((1, -1, 908), (1, 0, 912)))):
        for dx, dy, smoke in spots:
            out[(centre, dx, dy)] = (centre + dx + 3 * dy, smoke)
    return out


def displayed(d, tick):
    """The tile to draw at each place, as a list of 12,000 map values."""
    cells = [d["Map[%d][%d]" % (x, y)] & 0xffff
             for x in range(120) for y in range(100)]
    loop = loops(ani_tile())
    spots = chimneys()
    chimney = {}
    for still, smoke in spots.values():
        for t in [still] + list(range(smoke, smoke + 4)):
            chimney[t] = 1
    dark = d["flagBlink"] <= 0
    out = []
    for i, v in enumerate(cells):
        x, y = divmod(i, WORLD_Y)
        t = v & 1023
        if dark and v & 0x400 and not v & 0x8000:
            out.append(827)
            continue
        if t in chimney:
            for (centre, dx, dy), (still, smoke) in spots.items():
                cx, cy = x - dx, y - dy
                if 0 <= cx < 120 and 0 <= cy < 100:
                    c = cells[cx * WORLD_Y + cy]
                    if c & 1023 == centre:
                        t = smoke + tick % 4 if c & 0x8000 else still
                        break
            else:
                if v & 0x800 and t in loop:
                    t = loop[t][tick % len(loop[t])]
        elif v & 0x800 and t in loop:
            f = tick
            if 56 <= t < 64:         # fires near each other differ
                f = (tick + x * 5 + y * 3) % 8
            t = loop[t][f % len(loop[t])]
        out.append(t)
    return out


def raw(d, x, y):
    return d["Map[%d][%d]" % (x, y)] & 0xffff


def overlay_on(rows, d, kind, sx, sy, tile):
    """Puts the overlay's colours on a picture of the map's tiles. Hidden
    tiles aren't in it any more."""
    seen = {}
    for py, row in enumerate(rows):
        for px in range(len(row)):
            x, y = (sx + px) // tile, (sy + py) // tile
            if not (0 <= x < 120 and 0 <= y < 100):
                continue
            if (x, y) not in seen:
                shown = RULES.tile(kind, raw(d, x, y))
                seen[x, y] = (shown[1] if isinstance(shown, tuple) else None,
                              RULES.tint_at(kind, d, x, y))
            solid, tint = seen[x, y]
            if solid is not None:
                row[px] = solid
            if tint is not None:
                row[px] = overlays.mix(row[px], tint)


def sizes():
    text = open(REF + "/src/sim/w_tool.c").read()
    body = text[text.index("toolSize[] = {") + 14:]
    return [int(v) for v in re.findall(r"-?\d+", body[:body.index("}")])]


def draw_cursor(rows, x, y, tool, lit, sx, sy, tile):
    """As the design's (mockups.py, cursor), around the tool's tiles."""
    size = max(sizes()[tool], 1)
    s = mockups.Screen()
    s.px = rows
    left, top = ((v - (size > 1)) * tile - at for v, at in ((x, sx), (y, sy)))
    s.frame(left - 2, top - 2, size * tile + 4, size * tile + 4,
            mockups.BLACK, 1)
    s.frame(left - 1, top - 1, size * tile + 2, size * tile + 2,
            mockups.YELLOW if lit else mockups.WHITE, 2)


def chalk_lines(events):
    """The lines that the mouse's events leave, as the original keeps them
    (w_tool.c, ChalkTool and EraserTool): lists of points."""
    lines, tool = [], None
    for _, event in events:
        what, *at = event.split()
        if what == "tool":
            tool = at[0]
        elif what in ("down", "drag", "up") and tool in ("chalk", "eraser"):
            x, y = (int(v) for v in at)
            if tool == "eraser":
                lines = [l for l in lines if not any(
                    min(a[0], b[0]) <= x + 8 and max(a[0], b[0]) >= x - 8 and
                    min(a[1], b[1]) <= y + 8 and max(a[1], b[1]) >= y - 8
                    for a, b in zip(l, l[1:] or l))]
            elif what == "down":
                lines.append([(x - 5, y + 11)])
            elif lines[-1][-1] != (x - 5, y + 11):
                lines[-1].append((x - 5, y + 11))
    return [[(x // 16, y // 16) for x, y in l] for l in lines]


def chalk_pixels(lines, tile):
    """Where the lines are white, for tiles of 16, 8 or 2 pixels: 3 pixels wide,
    2 or 1."""
    out = set()
    for line in lines:
        if len(line) == 1 and tile > 2:
            # A round dot of 6 pixels, or 4.
            cx, cy = (v * tile + tile // 2 for v in line[0])
            # 6 by 6 as an X server fills it (XFillArc), or a smaller one.
            rows = ("...#..", ".#####", ".#####", "######", ".#####",
                    ".#####") if tile == 16 else (".##.", "####", "####", ".##.")
            r = len(rows) // 2
            out |= {(cx - r + x, cy - r + y) for y, row in enumerate(rows)
                    for x, c in enumerate(row) if c == "#"}
        elif len(line) == 1:
            pass                     # 1 by 1, which X leaves empty (BUG-028)
        for a, b in zip(line, line[1:]):
            (x0, y0), (x1, y1) = sorted((a, b), key=lambda p: p[::-1])
            dx, dy = x1 - x0, y1 - y0
            x0, y0 = x0 * tile, y0 * tile
            if tile == 2:
                out |= {(x0 + dx * i, y0 + dy * i) for i in range(3)}
                continue
            # From the line's first pixel, before its middle.
            x0, y0 = x0 + tile // 2 - 1, y0 + tile // 2 - 1
            wide = 3 if tile == 16 else 2
            if dx and dy:
                # An X server gives a slant of 3 pixels 5 in a row.
                first = 0 if dx < 0 else -2 if tile == 16 else -1
                out |= {(x0 + first + dx * i + j, y0 + i)
                        for i in range(tile + wide)
                        for j in range(5 if tile == 16 else 3)}
            else:
                out |= {(x0 + i, y0 + j)
                        for i in range(dx * tile + wide)
                        for j in range(dy * tile + wide)}
    return out


def titles():
    return re.findall(r'\{ "([^"]*)", (?:"[^"]*"|NULL), \d',
                      open("platform/play/live.c").read())


def draw_hud(rows, d, name, tool):
    """The design's, with the city's own figures."""
    class Now:
        year = d["CityTime"] // 48 + d["StartingYear"]
        month = d["CityTime"] % 48 // 4
        funds, tax = d["TotalFunds"], d["CityTax"]
        valves = d["RValve"], d["CValve"], d["IValve"]

    what, price = TOOLS[tool]
    s = mockups.Screen()
    s.px = rows
    mockups.hud(s, Now, what, price, name=name)


def bar_says(path, left, middle, right):
    """What is wrong with a picture's bottom bar, or None. Each of the three is
    a text and its colour. Nothing behind the bar can have these colours."""
    data = open(path, "rb").read()
    s = mockups.Screen()
    s.text(mockups.SX0, 214, *left)
    s.textc(mockups.CX, 214, *middle)
    s.textr(mockups.SX1, 214, *right)
    texts = {mockups.RED, mockups.WHITE, mockups.YELLOW}
    for y in range(210, 240):
        for x in range(320):
            v, = struct.unpack_from(">H", data, 2 * (y * 320 + x))
            if (v if v in texts else 0) != s.px[y][x]:
                return "the bottom bar doesn't say %s: %s" % (
                    [left[0], middle[0], right[0]], path)
    return None


NOTHING = "", mockups.WHITE
TOOL = "Bulldozer", mockups.WHITE
PRICE = "$1", mockups.YELLOW


def picture(d, tick, sx, sy, path, with_sprites=True, small=False, kind=0,
            cursor=None, hud=None, pick=None, chalk=(), menu=None):
    values = displayed(d, tick)
    for i in range(len(values)):
        if RULES.tile(kind, raw(d, *divmod(i, WORLD_Y))) == 0:
            values[i] = 0
    city = path + ".cty"
    open(city, "wb").write(bytes(3120) + struct.pack(">12000H", *values))
    rows = (render.render_small if small else render.render)(
        OUT + "/gen", city, sx, sy)
    if kind:
        overlay_on(rows, d, kind, sx, sy, 8 if small else 16)
    if with_sprites:
        open(path + ".sprites", "w").write(
            "".join("%d %d %d %d\n" % s for s in sprites(d)))
        render.draw_sprites(rows, OUT + "/gen", path + ".sprites", sx, sy,
                            small)
    for x, y in chalk_pixels(chalk, 8 if small else 16):
        if 0 <= x - sx < 320 and 0 <= y - sy < 240:
            rows[y - sy][x - sx] = mockups.WHITE
    if cursor:
        draw_cursor(rows, *cursor, sx, sy, 8 if small else 16)
    if hud:
        draw_hud(rows, d, *hud)
    if pick is not None:
        s = mockups.Screen()
        s.px = rows
        mockups.tools_over(s, ORIGINAL, pick, TOOLS[pick][1])
    if menu:
        s = mockups.Screen()
        s.px = rows
        s.shade()
        Menu.draw(s, **menu)
    render.write_png(path + ".png", rows)
    return b"".join(struct.pack(">320H", *r) for r in rows)


def city_map(d, view, by, path, kind=0):
    """The city map, as the design draws it (mockups.py, overlay_map). by: 1,
    or 2 for the zoomed-out view."""
    class Now:
        @staticmethod
        def tile(x, y):
            if RULES.tile(kind, raw(d, x, y)) == 0:
                return 0
            return render.tile_number(raw(d, x, y))

    s = mockups.Screen()
    s.fill(0, 0, 320, 240, mockups.PANEL)
    o = mockups.Original(REF)
    mockups.draw_mini(s, o, Now, 16, 24, 2)
    if kind:
        city = [r[16:256] for r in s.px[24:224]]
        overlay_on(city, d, kind, 0, 0, 2)
        for y, r in enumerate(city):
            s.px[24 + y][16:256] = r
    s.frame(14, 22, 244, 204, mockups.EDGE)
    mockups.map_title(s, o, kind)
    mockups.map_side(s, mockups.MAP_KEYS[kind])
    # The box is a pixel outside what the view shows, but stays on the edge.
    x, y = (16 + view[0] * by // 8, 24 + view[1] * by // 8)
    x0, y0 = max(x - 1, 14), max(y - 1, 22)
    s.frame(x0, y0, min(x + 40 * by + 1, 258) - x0,
            min(y + 30 * by + 1, 226) - y0, mockups.YELLOW, 1)
    render.write_png(path + ".png", s.px)
    return b"".join(struct.pack(">320H", *r) for r in s.px)


# ---- the 3DO ----------------------------------------------------------------

def disc(name, line, change=None):
    """The player's disc, with check.txt added if there is a line. change is
    called with the disc's folder."""
    d, iso = "%s/%s.disc" % (WORK, name), "%s/%s.iso" % (WORK, name)
    shutil.copytree(OUT + "/disc", d)
    if line:
        open(d + "/check.txt", "w").write(line + "\n")
    if change:
        change(d)
    code, text = run(["3dt", "pack", d, "-o", iso])
    if code:
        sys.exit(text)
    shutil.rmtree(d)
    return iso


def opera(name, iso, extra):
    log = "%s/%s.log" % (WORK, name)
    system = "%s/%s.sys" % (WORK, name)
    os.makedirs(system)
    code, text = run(["build/emu/oprun", "--core", CORE, "--system", system,
                      "--iso", iso, "--wall-timeout", "600", "--log", log]
                     + extra)
    said = open(log, errors="replace").read()
    os.remove(iso)
    return code, text, said


def keys_to(place, level=0):
    """The buttons that start a place, from the Start screen as it opens."""
    n = places().index(place)
    if place == 0:
        return ["r"] * level + ["a"]
    if isinstance(place, int):
        return ["down"] * (place + 1) + ["a", "a"]
    # Left and Right go by a page of the list.
    return ["down", "a"] + ["right"] * (n // 12) + ["down"] * (n % 12) + ["a"]


def pressed(t, keys):
    """Presses from t on, and when the next can be. After A a file is read."""
    out = []
    for key in keys:
        out += ["--press", "%d:4:%s" % (t, key)]
        t += 60 if key == "a" else 16
    return out, t


def play(name, extra, change=None, place="deadwood.cty", level=0):
    """The disc as the player has it, with a city started from the title."""
    return opera(name, disc(name, None, change),
                 pressed(700, ["p"])[0] + pressed(760, keys_to(place, level))[0] +
                 extra)


def png(path):
    data = open(path, "rb").read()
    v = struct.unpack(">%dH" % (len(data) // 2), data)
    render.write_png(path[:-7] + ".png",
                     [v[i:i + 320] for i in range(0, len(v), 320)])


def clamp(v, low, high):
    return min(max(v, low), high)


def case(c):
    """Returns the text to print, starting with "FAILED" if it did."""
    name, place, seed, frame, tick, events, view = c
    state, calls, d = original(name, place, seed, frame, events)
    over = OVER.get(name, 0)
    zoom = ZOOM.get(name, 0)
    # The view's furthest place, and how much smaller its pixels are.
    right, bottom, by = (656, 576, 2) if zoom else (1616, 1376, 1)
    top = -16
    hud = None
    if over == HUD:
        top, bottom = top - UP, bottom + DOWN
        hud = titles()[places().index(place)], DOZER
    shown = sprites(d)
    kind = view if isinstance(view, int) else view[0] if len(view) == 3 else 0
    if kind:
        at = [s for s in shown if s[0] == kind]
        if not at:
            return "FAILED %s: no sprite of type %d (%s)" % (name, kind, shown)
        px, py = view[1:] if isinstance(view, tuple) else (160, 120)
        view = ((at[0][2] + 24) // by - px, (at[0][3] + 24) // by - py)
        if hud and view != (clamp(view[0], -16, right),
                            clamp(view[1], top, bottom)):
            return "FAILED %s: the sprite can't be there" % name
        view = clamp(view[0], -16, right), clamp(view[1], top, bottom)
    sx, sy = view
    line = " ".join(str(v) for v in (
        places().index(place), seed, frame, sx + 16, sy + 48, tick, over,
        zoom, PICK.get(name, OVERLAY.get(name, 0)))
        + sum(((at,) + request(e) for at, e in events), ()))
    shot = "%s/%s.3do.rgb555" % (WORK, name)
    # "held" is seen up to 60 frames late, so each picture is 45 to 105
    # blanks after its overlay's turn began.
    tour = OVERLAY.get(name) == KINDS
    kinds = list(range(KINDS)) + [0] if tour else [OVERLAY.get(name, 0)]
    turns = ["%s/%s.3do.%s.rgb555" % (WORK, name, n)
             for n in overlays.NAMES + ["again"]]
    shots = sum((["--shot", "+%d:%s" % (45 + TOUR * k, turns[k])]
                 for k in range(len(turns))), []) if tour else ["--last-shot", shot]
    code, text, said = opera(name, disc(name, line), [
        "--frames", "20000", "--until", "play: held", "--tail",
        str(TOUR * len(turns) if tour else 4)] + shots)
    if code:
        return "FAILED %s: oprun %d: %s %s" % (name, code, text, said[-300:])
    m = re.search(r"play: state (\w+) calls (\w+) frame (\d+)", said)
    got = "%8s %8s %s" % m.groups()
    want = "%s %s %d" % (state, calls, frame)
    if got.replace(" ", "0") != want.replace(" ", "0"):
        return "FAILED %s: state, calls, frame: 3DO %s, original %s" % (
            name, got, want)
    dx, dy = (int(v) for v in
              re.search(r"play: shake (-?\d+) (-?\d+)", said).groups())
    if (d["ShakeNow"] == 0) != (dx == 0 and dy == 0):
        return "FAILED %s: shake %d %d, ShakeNow %d" % (
            name, dx, dy, d["ShakeNow"])
    menu = None
    if over == MENU:
        beside, line = divmod(PICK[name], 10)
        menu = {"entry": "Disasters" if beside == 2 else Menu.LINES[line],
                "beside": beside > 0, "asking": beside == 2,
                "at": line if beside == 2 else 0,
                "options": [on for _, on in options(place)],
                "priority": ([int(e.split()[1]) for _, e in events
                              if e.startswith("priority")] or [2])[-1]}
    # Half of each step when zoomed out, rounded down.
    vx = clamp(sx - dx // by, -16, right)
    vy = clamp(sy - dy // by, top, bottom)
    for turn, kind in enumerate(kinds):
        path = "%s/%s.pc%s" % (WORK, name,
                               "." + overlays.NAMES[kind] if tour else "")
        pc = city_map(d, view, by, path, kind) if over == MAP else picture(
            d, tick, vx, vy, path, True, zoom > 0, kind, hud=hud, menu=menu,
            pick=None if menu else PICK.get(name))
        png(turns[turn] if tour else shot)
        data = open(turns[turn] if tour else shot, "rb").read()
        wrong = sum(data[i:i + 2] != pc[i:i + 2] for i in range(0, len(pc), 2)
                    if not in_box(i // 2, over))
        if wrong or len(data) != len(pc):
            return "FAILED %s: %s, number %d: %d pixels differ (%s/%s.*.png)" % (
                name, overlays.NAMES[kind], turn, wrong, WORK, name)
    if OVERLAY.get(name):
        error = overlay_error(name, d, over, vx, vy, 8 if zoom else 16)
        if error:
            return "FAILED %s: %s" % (name, error)
    if over == STATUS:
        error = text_error(data, said, d)
        if error:
            return "FAILED %s: %s" % (name, error)
    # What each case is for must be in its picture.
    if (isinstance(c[6], int) or len(c[6]) == 3) and pc == picture(
            d, tick, vx, vy, "%s/%s.none" % (WORK, name), False, zoom > 0,
            hud=hud, menu=menu):
        return "FAILED %s: the sprite isn't in the picture" % name
    if name in FACTORIES:
        seen = set()
        for x in range(vx // 16 + 1, (vx + 320) // 16 - 1):
            for y in range(vy // 16 + 1, (vy + 240) // 16 - 1):
                v = d["Map[%d][%d]" % (x, y)] & 0xffff
                seen.add((v & 1023, v >> 15))
        if not FACTORIES[name] <= seen:
            return "FAILED %s: not every factory is in the picture" % name
    tile = 16 // by
    if name.endswith("-dark") and (d["flagBlink"] > 0 or 827 not in [
            t for i, t in enumerate(displayed(d, tick))
            if vx <= i // 100 * tile < vx + 320 - tile
            and vy <= i % 100 * tile < vy + 240 - tile]):
        return "FAILED %s: no lightning bolt in the picture" % name
    return "%s, frame %d: state %s, calls %s, picture the same (%d sprites, " \
        "shake %d %d)" % (name, frame, state, calls, len(shown), dx, dy)


def overlay_error(name, d, over, vx, vy, tile):
    """What the case's pictures don't have of their overlays, or None. A
    picture without them would only show that nothing else is wrong."""
    places = [(x, y) for x in range(120) for y in range(100)
              if over == MAP or (vx <= x * tile <= vx + 320 - tile and
                                 vy <= y * tile <= vy + 240 - tile)]
    seen, plain = set(), []
    for kind in (range(1, KINDS) if OVERLAY[name] == KINDS else
                 [OVERLAY[name]]):
        shown = [RULES.tile(kind, raw(d, *p)) for p in places]
        tints = {RULES.tint_at(kind, d, *p) for p in places} - {None}
        if shown.count(None) == len(shown) and not tints:
            plain.append(overlays.NAMES[kind])
        elif kind == overlays.NAMES.index("power") and len(
                {s for s in shown if isinstance(s, tuple)}) < 2:
            return "the power map has only one colour here"
        seen |= tints
    if plain != EDGES.get(name, []):
        return "nothing changes here with: %s" % ", ".join(plain)
    # The four values' tints, or three of either in a corner or of the changes'.
    if len(seen) < {KINDS: 3 if name in EDGES else 4, overlays.NAMES.index("growth"): 3}.get(
            OVERLAY[name], 0):
        return "only %d tints" % len(seen)
    return None


def in_box(pixel, over):
    """Whether a pixel is in the box of the text (main.c, SAFE_X and on)."""
    x, y = pixel % 320, pixel // 320
    return over == STATUS and 16 <= x < 16 + 288 and 16 <= y < 16 + 10 * 3


def text_error(data, said, d):
    """What is wrong with the text over the map, or None."""
    rows = re.findall(r"play: row (.*)", said)
    want = ["People %d" % d["CityPop"],
            r"Frame \d+ ms, worst \d+, \d+ a second",
            r"Drawing \d+\.\d ms worst, 30/20"]
    if len(rows) != len(want) or not all(
            re.fullmatch(w, r) for w, r in zip(want, rows)):
        return "the text is %s, not %s" % (rows, want)
    # DrawText8 has capitals only.
    font = {}
    for r, row in enumerate(rows):
        for c, ch in enumerate(row.upper()):
            shape = tuple(
                data[2 * i:2 * i + 2] == b"\x63\x18"
                for y in range(16 + 10 * r, 26 + 10 * r)
                for i in range(320 * y + 16 + 8 * c, 320 * y + 24 + 8 * c))
            if any(shape) == (ch == " "):
                return "row %d: %r is blank, or a blank isn't" % (r, ch)
            if font.setdefault(ch, shape) != shape:
                return "row %d: %r looks different elsewhere" % (r, ch)
    shapes = [s for ch, s in font.items() if ch != "0"]
    if len(set(shapes)) != len(shapes):
        return "two characters look the same"
    return None


def replayed(path):
    """A script of the tools, as button presses (inputcheck.py), on the disc:
    its last frame must be the golden trace's."""
    name = os.path.basename(path)[:-4]
    script, want = inputcheck.as_presses(path)
    head, presses = script
    frame, _, _, state, calls = want[-1].split()[1:]
    place = inputcheck.place_of(head["start"])[0]

    def change(d):
        presses.write(d + "/replay.txt")

    line = "%d %s %s 16 48 0 0 0 0" % (place, head["seed"][0], frame)
    code, text, said = opera("replay-" + name, disc("replay-" + name, line,
                                                    change),
                             ["--frames", "120000", "--until", "play: held"])
    m = re.search(r"play: state (\w+) calls (\w+) frame (\d+)", said)
    got = m and (m.group(1).zfill(8), m.group(2).zfill(8), m.group(3))
    if code or got != (state, calls, frame):
        return "FAILED replay %s: oprun %d, %s, want %s: %s" % (
            name, code, got, (state, calls, frame), said[-300:])
    return "replay %s, frame %s: state %s, calls %s" % (name, frame, state,
                                                        calls)


# What a player does with the buttons on map 42, which has clear land here.
# A tool, where it is used, and where it is dragged to. The first has all of
# them but the airport, which leaves no money for the rest.
SESSIONS = {
    "builds": (1400, [
        ("res", (91, 44)), ("com", (95, 44)), ("ind", (99, 44)),
        ("fire", (103, 44)), ("police", (91, 48)), ("park", (103, 48)),
        ("road", (104, 46), (90, 46)), ("rail", (90, 51), (104, 51)),
        ("wire", (104, 52), (90, 52)), ("dozer", (90, 46)),
        ("query", (91, 44)), ("chalk", (99, 54), (102, 57)),
        ("eraser", (102, 57)), ("stadium", (95, 48)), ("seaport", (91, 54)),
        ("coal", (99, 48)), ("nuclear", (95, 54))]),
    "builds-out": (1300, [
        ("c",), ("airport", (95, 40)), ("coal", (87, 40)),
        ("wire", (90, 41), (93, 41)), ("road", (86, 45), (92, 38)),
        ("res", (88, 48), (94, 48)), ("dozer", (95, 40)), ("p",), ("map",),
        ("x",),                      # no HUD
        ("road", (97, 41))]),
    # A stays down to the end: the cursor is yellow, 6 by 6, and 3 by 3.
    "holds": (400, [("airport", (62, 53), "stay")]),
    # X with the view past the map's top, and then down: no tile stays dark.
    "hides": (900, [("dozer", (60, 0)), ("x",), ("dozer", (60, 50))]),
    # The tools chosen on their screen. B ends a drag, and A, which is down when
    # the screen goes, builds nothing.
    "picks": (1100, [
        ("coal", (91, 44)), ("res", (95, 44)), ("wire", (93, 45), (93, 47)),
        ("b",), ("park", (99, 44)), ("airport", (91, 50)),
        ("nuclear", (99, 50)), ("road", (99, 46), (104, 46)),
        ("dozer", (104, 46))]),
    "holds-out": (400, [("c",), ("res", (58, 47), (61, 50), "stay")]),
}

# Chalk: rows, columns and slants both ways, corners, a line over itself, dots,
# lines behind both bars and past the screen. The eraser takes the second line
# and the first dot, each at a tile that the line was drawn at.
CHALK = [
    ("chalk", (52, 45), (68, 45), (68, 55), (60, 47), (52, 55), (52, 45)),
    ("chalk", (57, 53), (59, 53)), ("chalk", (58, 51)), ("chalk", (64, 52)),
    ("chalk", (66, 57), (54, 57), (54, 44), (54, 47)),
    ("chalk", (57, 43), (63, 43), (59, 47), (65, 47), (61, 43)),
    ("eraser", (58, 54), (58, 53)), ("eraser", (58, 51)),
    ("chalk", (60, 49), (60, 52))]
SESSIONS["chalks"] = 1400, CHALK
SESSIONS["chalks-out"] = 1400, [("c",)] + CHALK + [
    ("chalk", (45, 36), (45, 63), (72, 63), (60, 51))]
# The map's first row and column.
SESSIONS["chalks-corner"] = 1300, [
    ("chalk", (0, 0), (3, 0), (3, 3), (0, 0)), ("chalk", (5, 0)),
    ("chalk", (0, 5)), ("chalk", (8, 0), (8, 2)), ("eraser", (8, 0))]
# How many lines are left.
CHALKED = {"chalks": 5, "chalks-out": 6, "chalks-corner": 3}


def beside(tool, key):
    """The tool that a button goes to on the tools' screen, from the design's
    places: along the rows, or the nearest middle in the row above or below."""
    flat = sum(mockups.TOOL_ROWS, ())
    if key in ("left", "right"):
        return flat[(flat.index(tool) + (key == "right" or -1)) % len(flat)]
    middle = {t: x + len(i[0]) / 2
              for t, x, _, i in mockups.tool_places(ORIGINAL, None)}
    rows = mockups.TOOL_ROWS
    row = next(n for n, r in enumerate(rows) if tool in r)
    return min(rows[(row + (key == "down" or -1)) % len(rows)],
               key=lambda t: abs(middle[t] - middle[tool]))


def way_to(tool, want):
    """The shortest way there."""
    ways = {tool: []}
    at = [tool]
    for t in at:
        for key in ("left", "right", "up", "down"):
            to = beside(t, key)
            if to not in ways:
                ways[to] = ways[t] + [key]
                at.append(to)
    return ways[want]


ORDER = [int(v) for v in re.search(
    r"order\[CU_TOOLS\] = \{([^}]*)\}",
    open("platform/input/cursor.c").read()).group(1).split(",")]


def player(name):
    """A player's buttons, and the original with a mouse that does the same."""
    frame, does = SESSIONS[name]
    presses, t, uses = [], 900, []
    at, tool = [60, 50], ORDER.index(inputcheck.TOOLS.index("dozer"))

    def tap(keys, use=""):
        """Long enough for a picture to see it, and too short to repeat."""
        nonlocal t
        presses.extend(["--press", "%d:4:%s" % (t, keys)])
        t += 8

    def go(to):
        while at != list(to):
            keys = []
            for i, names in enumerate((("left", "right"), ("up", "down"))):
                if at[i] != to[i]:
                    keys.append(names[to[i] > at[i]])
                    at[i] += 1 if to[i] > at[i] else -1
            tap(",".join(keys))

    for what, *way in does:
        if what in ("c", "x"):
            tap(what)
            continue
        # A is down all the time that the menu opens and closes, and then
        # when the city map closes. It must not build again.
        if what in ("p", "map", "b"):
            keys = [(0, 70, "a"), (12, 4, what), (46, 4, what)]
            if what != "map":
                uses.append((tuple(at),))
            if what == "map":
                keys = [(0, 4, "p"), (16, 4, "a"), (100, 40, "a")]
            for after, length, key in keys:
                presses.extend(["--press", "%d:%d:%s" % (t + after, length,
                                                         key)])
            t += 160
            continue
        want = ORDER.index(inputcheck.TOOLS.index(what))
        by = (want - tool) % len(ORDER)
        left = by > len(ORDER) // 2
        if name == "picks":
            tap("b")
            t += 16                  # until the city holds
            for key in way_to(ORDER[tool], ORDER[want]):
                tap(key)
            tap("a")
            t += 12
        else:
            for _ in range(len(ORDER) - by if left else by):
                tap("l" if left else "r")
        tool = want
        stay = way[-1] == "stay"
        uses.append(tuple(way))
        if stay:
            way.pop()
        go(way[0])
        start, first = len(presses), t
        t += 4
        for to in way[1:]:
            go(to)
        presses[start:start] = ["--press", "%d:%d:a" % (
            first, 9999 if stay else t + 4 - first)]
        t += 8
    place, seed, tick = 0, 42, 3
    shot = "%s/%s.3do.rgb555" % (WORK, name)
    line = "%d %d %d 16 48 %d 4 0 0" % (places().index(place), seed, frame,
                                        tick)
    code, text, said = opera(name, disc(name, line), presses + [
        "--frames", "20000", "--until", "play: held", "--tail", "4",
        "--last-shot", shot])
    if code:
        return "FAILED %s: oprun %d: %s %s" % (name, code, text, said[-300:])
    did = [tuple(int(v) for v in m) for m in re.findall(
        r"play: tool (\d+) (\d+) frame (\d+)", said)]
    asked = "".join("R %d %d %d\n" % (f, k, a) for k, a, f in did)
    events = [(int(e.split()[0][1:]), e.split(" ", 1)[1])
              for e in inputcheck.mouse(asked)]
    state, calls, d = original(name, place, seed, frame, events)
    m = re.search(r"play: state (\w+) calls (\w+) frame (\d+)", said)
    got = m.group(1).zfill(8), m.group(2).zfill(8), int(m.group(3))
    if got != (state, calls, frame):
        return "FAILED %s: state, calls, frame: 3DO %s, original %s" % (
            name, got, (state, calls, frame))
    # Every press must have arrived, where it was meant.
    downs = [divmod(a, WORLD_Y) for k, a, _ in did if k == 6]
    ups = [divmod(a, WORLD_Y) for k, a, _ in did if k == 8]
    # P and B ended another use of the same tool.
    stays = bool(uses) and uses[-1][-1] == "stay"
    if stays:
        uses[-1] = uses[-1][:-1]
    if downs != [w[0] for w in uses] or ups != [
            w[-1] for w in uses[:len(uses) - stays]]:
        return "FAILED %s: used at %s to %s" % (name, downs, ups)
    # And built what it should have, but for what was bulldozed after.
    for centre in {
            "builds": [w[0] for w in uses[:6] + uses[13:]],
            "builds-out": [(87, 40), (88, 48), (94, 48)],
            "holds": [], "holds-out": [], "hides": [],
            "chalks": [], "chalks-out": [], "chalks-corner": [],
            "picks": [(91, 44), (95, 44), (91, 50), (99, 50)]}[name]:
        # Zones grow and stadiums play, so only that it is a zone's centre.
        # The park is no zone.
        if not raw(d, *centre) & 0x400 and centre != uses[5][0]:
            return "FAILED %s: nothing built at %s" % (name, centre)
    x, y, now, sx, sy, zoom, core, lit, hud = (int(v) for v in re.search(
        r"play: cursor (\d+) (\d+) tool (\d+), view (-?\d+) (-?\d+) "
        r"zoom (\d), core's tool (\d+), lit (\d), HUD (\d)", said).groups())
    if [x, y] != at or now != ORDER[tool] or core != now or lit != stays or \
            hud != (("x",) not in does):
        return "FAILED %s: the cursor is at %d %d with tool %d" % (name, x, y,
                                                                   now)
    chalk = chalk_lines(events)
    if len(chalk) != CHALKED.get(name, 0):
        return "FAILED %s: %d lines of chalk" % (name, len(chalk))
    pc = picture(d, tick, sx, sy, "%s/%s.pc" % (WORK, name), True, zoom > 0,
                 0, (x, y, now, lit), hud and ("New city", now), chalk=chalk)
    png(shot)
    data = open(shot, "rb").read()
    wrong = sum(data[i:i + 2] != pc[i:i + 2] for i in range(0, len(pc), 2))
    if wrong or len(data) != len(pc):
        return "FAILED %s: %d pixels differ (%s/%s.*.png)" % (name, wrong,
                                                              WORK, name)
    return "%s, frame %d: %d tools by button, %d steps of a drag, state %s, " \
        "calls %s, picture and cursor the same" % (
            name, frame, len(uses), sum(k == 7 for k, _, _ in did), state,
            calls)


def restarted(_):
    """A new city from a new city: the original takes the bulldozer in hand
    again, so the cursor must have it too, back in the middle."""
    # The road is three before the bulldozer.
    presses, _ = pressed(900, ["l", "l", "l", "right"] +
                         Menu().to("Choose City!") + keys_to(0, 2))
    line = "%d 42 1100 16 48 3 4 0 0" % places().index(0)
    code, text, said = opera("restarted", disc("restarted", line), presses + [
        "--frames", "20000", "--until", "play: held"])
    took = [int(k) for k in re.findall(r"play: tool 5 (\d+)", said)]
    end = re.search(r"play: cursor (\d+ \d+ tool \d+), .*(, core's tool \d+)",
                    said)
    loads = re.findall(r"play: request 1 (\d+)", said)
    if code or took != [6, 8, 9] or loads != [str(places().index(0) + 512)] or \
            not end or end.groups() != ("60 50 tool 7", ", core's tool 7"):
        return "FAILED restarted: oprun %d, tools %s, places %s, cursor %s" % (
            code, took, loads, end and end.groups())
    return "restarted: a second new city starts with the bulldozer in hand"


def chalk_map(_):
    """The city map with the chalk's lines, and without: only they differ."""
    presses, shots, t, menu = [], [], 2400, Menu()

    def press(keys, length=4, after=16):
        nonlocal t
        presses.extend(["--press", "%d:%d:%s" % (t, length, keys)])
        t += length + after

    def city_map_shot():
        # Paused first, so that nothing else changes.
        for key in ([] if shots else menu.to("Speed", "Pause") + ["p"]
                    ) + menu.to("Maps"):
            press(key)
        t_ = t + 60
        shots.append("%s/chalk-map-%d.rgb555" % (WORK, len(shots)))
        presses.extend(["--shot", "%d:%s" % (t_, shots[-1])])
        return t_ + 20

    t = city_map_shot()
    press("c")
    way = ORDER.index(inputcheck.TOOLS.index("chalk")) - ORDER.index(DOZER)
    for _ in range(abs(way)):
        press("r" if way > 0 else "l")
    at, line = [0, 0], [(0, 0)]      # from where the cursor starts
    presses.extend(["--press", "%d:400:a" % t])
    t += 10
    for keys, dx, dy in (("right", 1, 0), ("right,down", 1, 1), ("down", 0, 1),
                         ("left,down", -1, 1), ("left", -1, 0),
                         ("left,up", -1, -1), ("up", 0, -1)):
        for _ in range(2):
            press(keys, after=6)
            at = [at[0] + dx, at[1] + dy]
            line.append(tuple(at))
    t += 400
    t = city_map_shot()
    # Another kind of map, and back.
    press("r", after=40)
    press("l", after=40)
    shots.append(WORK + "/chalk-map-again.rgb555")
    presses.extend(["--shot", "%d:%s" % (t, shots[-1])])
    t += 20
    press("c")
    # The eraser on the line's end takes the only line.
    press("r")
    press("a")
    t = city_map_shot()
    press("c")
    # A dot, which the original doesn't show here, a line, and another city.
    press("l")
    press("a")
    press("left")
    press("left")
    presses.extend(["--press", "%d:80:a" % t])
    t += 10
    press("left")
    press("left", after=80)
    t = city_map_shot()
    press("c")
    more, t = pressed(t, menu.to("Choose City!") + keys_to("yokohama.cty"))
    presses.extend(more)
    t += 500
    for key in menu.to("Maps"):
        press(key)
    shots.append(WORK + "/chalk-map-city.rgb555")
    presses.extend(["--shot", "%d:%s" % (t + 60, shots[-1])])
    code, text, said = play("chalk-map",
                            presses + ["--frames", str(t + 200)])
    if code or "fatal" in said:
        return "FAILED chalk-map: oprun %d: %s %s" % (code, text, said[-300:])
    before, after, again, wiped, more, city = (
        struct.unpack(">76800H", open(s, "rb").read()) for s in shots)
    for shot in shots:
        png(shot)
    # The line ended 4 steps to the right of the cursor's last place here. After
    # that it is in the other city.
    x0, y0 = (int(v) for v in re.findall(r"play: cursor (\d+) (\d+)", said)[-2])
    x0 += 4
    line = [(x0 + x - at[0], y0 + y - at[1]) for x, y in line]
    def spots(*lines):
        return {(24 + y) * 320 + 16 + x for x, y in chalk_pixels(lines, 2)}

    def whites(shot):
        return {i for i in range(76800) if shot[i] & 0x7fff == mockups.WHITE
                and i // 320 < 226 and i % 320 < 258}

    want = spots(line)
    # But for the view's box, which moved with the cursor.
    got = {i for i in range(76800) if before[i] != after[i] and
           mockups.YELLOW not in (before[i] & 0x7fff, after[i] & 0x7fff)}
    if got != want or {after[i] & 0x7fff for i in want} != {mockups.WHITE}:
        return "FAILED chalk-map: %d pixels, not %d" % (len(got), len(want))
    if again != after:
        return "FAILED chalk-map: not the same after another map"
    x, y = line[-1]
    short = [(x - i, y) for i in (2, 3, 4)]
    clean = whites(before)
    if whites(wiped) != clean or whites(more) != clean | spots(short) or \
            whites(city) & spots(short, line) or city == more:
        return "FAILED chalk-map: %d, %d and %d white pixels" % (
            len(whites(wiped)), len(whites(more)), len(whites(city)))
    return "chalk-map: a line of %d steps on the city map" % (len(line) - 1)


def picked(_):
    """The tools' screen from a running city: every tool chosen, the way
    between them, and B and A."""
    keys = ["right"] * 18 + ["down"] * 3 + ["up"] * 4 + ["left", "left"] + [
        "down", "right", "up"] * 5 + ["r", "l", "l"]
    presses, shots, t, tool = ["--press", "2400:4:b"], [], 2440, DOZER
    for key in keys:
        presses += ["--press", "%d:4:%s" % (t, key)]
        tool = beside(tool, {"l": "left", "r": "right"}.get(key, key))
        shots.append((tool, "%s/picked-%d.rgb555" % (WORK, len(shots))))
        presses += ["--shot", "%d:%s" % (t + 11, shots[-1][1])]
        t += 14
    # B leaves the bulldozer in hand. Opened again it is the one chosen.
    bars = [WORK + "/picked-%s.rgb555" % n for n in ("left", "taken")]
    presses += ["--press", "%d:4:b" % t, "--shot", "%d:%s" % (t + 30, bars[0]),
                "--press", "%d:4:b" % (t + 40), "--press", "%d:4:down" % (t + 70),
                "--press", "%d:4:a" % (t + 84),
                "--shot", "%d:%s" % (t + 110, bars[1])]
    code, text, said = play("picked",
                            presses + ["--frames", str(t + 500)])
    if code or "fatal" in said:
        return "FAILED picked: oprun %d: %s %s" % (code, text, said[-300:])
    want = {}
    for tool, shot in shots:
        if tool not in want:
            s = mockups.Screen()
            mockups.tools_over(s, ORIGINAL, tool, TOOLS[tool][1])
            want[tool] = [struct.pack(">308H", *r[6:314]) for r in s.px[8:230]]
        data = open(shot, "rb").read()
        if [data[2 * (y * 320 + 6):2 * (y * 320 + 314)]
                for y in range(8, 230)] != want[tool]:
            png(shot)
            return "FAILED picked: %s isn't with %s chosen" % (
                shot, TOOLS[tool][0])
    if len(want) != 18:
        return "FAILED picked: only %d tools were chosen" % len(want)
    below = beside(DOZER, "down")
    for shot, tool in zip(bars, (DOZER, below)):
        png(shot)
        error = bar_says(shot, (TOOLS[tool][0], mockups.WHITE), NOTHING,
                         (TOOLS[tool][1], mockups.YELLOW))
        if error:
            return "FAILED picked: " + error
    opened = re.findall(r"play: tools (open|left), frame (\d+)", said)
    if [w for w, _ in opened] != ["open", "left"] * 2 or \
            opened[0][1] != opened[1][1] or \
            "frames in us" not in said.split("play: tools left")[2]:
        return "FAILED picked: the city didn't hold and go on: %s" % opened
    return "picked: all 18 tools, %d steps between them, and the city holding" \
        % len(keys)


def notice_error(path, over):
    """What is wrong with a notice over the city, or None."""
    s = mockups.Screen()
    over(s, ORIGINAL)
    data = struct.unpack(">76800H", open(path, "rb").read())
    png(path)
    # Around it, and where it is see-through, every pixel is half as bright.
    wrong = sum(a != b if b else a & ~0x3def != 0 for a, b in
                zip(data, sum(s.px, [])))
    # The HUD's line under its bar would be there, without the map over it.
    line = mockups.EDGE >> 1 & 0x3def
    if all(data[320 * y + x] == line for y in (34, 35) for x in range(16)):
        return "the HUD is behind it: " + path
    return wrong and "%d pixels aren't the design's: %s" % (wrong, path)


def lost(_):
    """Hamburg, left alone until it is lost. Its screen leads to the Start screen,
    without a way back, and another game starts from there."""
    # A test's disc, because with another seed it can be won.
    line = "%d 8 6000 16 48 3 4 0 0" % places().index(3)
    code, text, said = opera("lost-when", disc("lost-when", line), [
        "--frames", "60000", "--until", "play: lost"])
    m = re.search(r"until (\d+)", text)
    if code or not m:
        return "FAILED lost: oprun %d: %s %s" % (code, text, said[-300:])
    # oprun looks at the log every 60 blanks, so it was lost in the 60 before.
    # A and B go down all the while. A counts after a second, and B never.
    end = int(m.group(1))
    times = range(end - 60, end + 140, 4)
    shots = ["%s/lost-%d.rgb555" % (WORK, t) for t in times]
    extra = ["--frames", str(end + 500)]
    for t, shot in zip(times, shots):
        extra += ["--shot", "%d:%s" % (t, shot)]
    for t in range(end - 60, end + 300, 10):
        extra += ["--press", "%d:4:a,b" % t]
    extra += ["--press", "%d:4:a" % (end + 330)]
    code, text, said = opera("lost", disc("lost", line), extra)
    if code or "fatal" in said:
        return "FAILED lost: oprun %d: %s %s" % (code, text, said[-300:])
    s = mockups.Screen()
    mockups.start(s, ORIGINAL, 0, 0, None, False)
    start = struct.pack(">76800H", *sum(s.px, []))
    errors = [notice_error(shot, mockups.lose_over) for shot in shots]
    there = [t for t, e in zip(times, errors) if not e]
    starts = [t for t, shot in zip(times, shots)
              if open(shot, "rb").read() == start]
    if not there:
        return "FAILED lost: no notice: %s" % errors[-1]
    if there != list(range(there[0], there[-1] + 4, 4)) or \
            not 52 <= there[-1] - there[0] <= 84:
        return "FAILED lost: the notice is there at %s" % there
    if not starts or starts[0] < there[-1]:
        return "FAILED lost: the Start screen isn't the design's"
    after = said.split("play: lost")[1:]
    if len(after) != 1 or not re.search(
            r"play: request 1 32, .*play: started with 20000\n",
            after[0], re.S) or "left" in after[0]:
        return "FAILED lost: no new city after it: %s" % said[-300:]
    return "lost: its screen for %d blanks, though A is tapped, then the " \
        "Start screen, and a new city" % (there[-1] - there[0])


def won(notices):
    """Boston, left alone until it is won, with a tool in use. After its screen it
    goes on, and the city is the original's. With Notices off there is none."""
    name, place, seed, frame, tick = "won-%d" % notices, 7, 7, 4300, 3
    line = "%d %d %d 16 48 %d 4 0 0" % (places().index(place), seed, frame,
                                        tick)
    shots = [WORK + "/won-%s.rgb555" % n for n in ("notice", "early")]
    extra, events = ["--frames", "60000"], []
    if notices:
        # A is down nearly all the time, then, and its next press closes it.
        # The score is close: with Query in use all along, which only changes
        # the clock, it is lost. So it begins 300 blanks before the end.
        by = ORDER.index(inputcheck.TOOLS.index("query")) - ORDER.index(DOZER)
        for n in range(abs(by)):
            extra += ["--press", "%d:4:%s" % (6700 + 20 * n,
                                              "r" if by > 0 else "l")]
        for t in range(6840, 9000, 200):
            extra += ["--press", "%d:190:a" % t]
        extra += ["--until", "play: won", "--tail", "4000",
                  "--shot", "+30:" + shots[0], "--press", "+40:20:b,c",
                  "--shot", "+62:" + shots[1]]
    else:
        line += " 5 9 14"
        events = [(5, "option notices 0")]
        extra += ["--until", "play: held"]
    code, text, said = opera(name, disc(name, line), extra)
    if code or "fatal" in said:
        return "FAILED won: oprun %d: %s %s" % (code, text, said[-300:])
    ends = re.findall(r"play: (won|lost), frame (\d+)", said)
    did = [tuple(int(v) for v in m) for m in re.findall(
        r"play: tool (\d+) (\d+) frame (\d+)", said)]
    if [e for e, _ in ends] != ["won"] * notices:
        return "FAILED won: the ends are %s" % ends
    if notices:
        at = int(ends[0][1])
        for shot in shots:
            error = notice_error(shot, mockups.win_over)
            if error:
                return "FAILED won: " + error
        # The tool's button went up before the notice, and down again later.
        last = [k for k, _, f in did if f <= at]
        left = re.search(r"play: start screen left, frame (\d+)", said)
        if last[-1] != 8 or did[len(last) - 1][2] != at or \
                len(last) == len(did) or not left or int(left.group(1)) != at:
            return "FAILED won: at %d, left %s, tools %s" % (at, left, did)
        events = [(int(e.split()[0][1:]), e.split(" ", 1)[1])
                  for e in inputcheck.mouse("".join(
                      "R %d %d %d\n" % (f, k, a) for k, a, f in did))]
    state, calls, d = original(name, place, seed, frame, events)
    m = re.search(r"play: state (\w+) calls (\w+) frame (\d+)", said)
    got = m and (m.group(1).zfill(8), m.group(2).zfill(8), int(m.group(3)))
    if got != (state, calls, frame):
        return "FAILED won: state, calls, frame: 3DO %s, original %s" % (
            got, (state, calls, frame))
    # It was won, or the run without the notice would show nothing.
    if d["ScoreWait"] or not d["ScoreType"] or d["SimSpeed"] == 0:
        return "FAILED won: the original has no score yet"
    return "won, %s: %sstate %s, calls %s at frame %d" % (
        "with its screen" if notices else "with Notices off",
        "at frame %d, and it goes on: " % at if notices else "", state, calls,
        frame)


def dropped(key):
    """Boston is won, and the menu or the tools are asked for while its last frame
    runs. They don't open, then or after the notice, and the city goes on."""
    name, place, seed, frame = "dropped-" + key, 7, 7, 4300
    line = "%d %d %d 16 48 3 4 1 0" % (places().index(place), seed, frame)
    # The log is looked at every 60 blanks, and the frame takes 120 more.
    code, text, said = opera(name, disc(name, line), [
        "--frames", "60000", "--until", "play: the last frame goes on",
        "--tail", "3000", "--press", "+10:4:" + key, "--press", "+300:4:a"])
    if code or "fatal" in said:
        return "FAILED dropped: oprun %d: %s %s" % (code, text, said[-300:])
    if not re.search(r"goes on\n(?:(?!play: won).)*play: a screen asked for is "
                     r"dropped\n(?:(?!play: won).)*play: won", said, re.S):
        return "FAILED dropped: %s wasn't asked for in time: %s" % (
            key, said[-300:])
    after = said.split("play: won")[1]
    state, calls, _ = original(name, place, seed, frame, [])
    m = re.search(r"play: state (\w+) calls (\w+) frame (\d+)", after)
    got = m and (m.group(1).zfill(8), m.group(2).zfill(8), int(m.group(3)))
    if got != (state, calls, frame) or "play: menu" in after or \
            "play: tools" in after:
        return "FAILED dropped: after %s: %s, original %s" % (
            key, got, (state, calls, frame))
    return "%s during a scenario's last frame opens nothing, and the city " \
        "goes on" % {"b": "B", "p": "P"}[key]


def follows(_):
    """What ends the menu's Follow: the city map's A, A, and the sprite going.
    The D-pad is in buttons."""
    items, t = [], 2400

    def press(keys, length=4, after=16):
        nonlocal t
        items.extend(["--press", "%d:%d:%s" % (t, length, keys)])
        t += length + after

    menu = Menu()

    def choose(*what, last=()):
        """The menu, with last before the last A."""
        for key in menu.to(*what)[:-1] + list(last):
            press(key)

    choose("Testing", "Follow")
    press("a", after=150)
    choose("Maps")                   # the box to the other corner
    press("a", after=40)
    press("left,up", 60)
    press("a", after=200)
    choose("Testing", "Follow")
    press("a", after=150)
    press("a", after=200)            # the bulldozer
    choose("Disasters", "Tornado")   # each frame 1 in 500 goes
    press("a", after=60)
    # The last kind: it, or an explosion. Or, if chance has taken it already,
    # another one that goes in time.
    choose("Testing", "Follow", last=["left"])
    press("a", after=20000)
    code, text, said = play("follows", items + [
        "--frames", str(t), "--until", "play: follow ends: gone",
        "--tail", "120"])
    if code or "fatal" in said:
        return "FAILED follows: oprun %d: %s %s" % (code, text, said[-300:])
    parts = re.split(r"play: follow (\d)\n", said)
    ends = re.findall(r"play: follow ends: (.*)", said)
    if ends != ["moved by the map", "moved or built", "gone"] or \
            len(parts) != 7:
        return "FAILED follows: %s, kinds %s" % (ends, parts[1::2])
    # Left goes to the kind before it, of those there are.
    have = int(re.findall(r"play: kinds (\d+)", said)[2])
    kinds = [k for k in range(1, 9) if have >> k & 1]
    was = int(parts[3])
    was = was if was in kinds else min(
        kinds, key=lambda k: (k - was) % 8)      # the menu opens at the next
    if int(parts[5]) != kinds[kinds.index(was) - 1]:
        return "FAILED follows: Left from %d to %s, of %s" % (was, parts[5],
                                                              kinds)
    for kind, part in zip(parts[1::2], parts[2::2]):
        before, after = part.split("play: follow ends")
        if "following type %s" % kind not in before or "following" in after:
            return "FAILED follows: kind %s: %s" % (kind, part[-300:])
    place = re.search(r"play: city map left for (\S+ \S+),", parts[2]).group(1)
    views = re.findall(r"play: view (\S+ \S+)", parts[2].split(
        "play: follow ends")[1])
    if any(v != place for v in views):
        return "FAILED follows: the view left %s for %s" % (place, views)
    return "follows: ended by the city map, by A, and by the sprite going"


def played(_):
    """The player's own disc: the menu, a scenario, a monster, the pace."""
    # First the cursor: Left for 2 seconds. A step at once, the next after 14
    # blanks, then one every 4, and from the 60th on every 2: 42 tiles.
    presses, menu = ["--press", "2200:120:left"], Menu()
    more, t = pressed(2400, menu.to("Choose City!") + keys_to(5)[:-1])
    presses += more + ["--press", "%d:4:a" % (t + 40)]
    # When it loads isn't known exactly, so there are pictures all through.
    loads = ["%s/loading-%d.rgb555" % (WORK, i) for i in range(8)]
    for i, shot in enumerate(loads):
        presses += ["--shot", "%d:%s" % (t + 46 + 6 * i, shot)]
    t += 400
    for button in menu.to("Disasters", "Monster"):
        presses += ["--press", "%d:4:%s" % (t, button)]
        t += 30
    presses += ["--shot", "%d:%s/tokyo.rgb555" % (t + 600, WORK)]
    # The city map, from a running city, for 3 seconds. Then it goes on.
    t += 620
    for button in menu.to("Maps"):
        presses += ["--press", "%d:4:%s" % (t, button)]
        t += 20
    presses += ["--press", "%d:4:c" % (t + 180)]
    code, text, said = play("played",
                            presses + ["--frames", str(t + 600)])
    if code:
        return "FAILED played: oprun %d: %s" % (code, text)
    for shot in ("tokyo",):
        png("%s/%s.rgb555" % (WORK, shot))
    if all(bar_says(shot, ("Loading", mockups.RED), NOTHING, NOTHING)
           for shot in loads):
        return "FAILED played: no picture says Loading"
    asked = re.findall(r"play: request (\d+) (\d+)", said)
    want = [("1", str(places().index("deadwood.cty"))),
            ("1", str(places().index(5))), ("4", "0")]
    if asked != want or "fatal" in said:
        return "FAILED played: requests %s, want %s" % (asked, want)
    # The first is where the city starts.
    stop = re.search(r"play: view (\d+) (\d+)\nplay: cursor (\d+) (\d+)",
                     said[said.index("play: cursor"):])
    x = stop and int(stop.group(3))
    # The view keeps the cursor 56 pixels inside the screen.
    if not stop or abs(x - (110 - 42)) > 1 or int(stop.group(1)) != x * 16 - 56:
        return "FAILED played: Left moved the view and cursor to %s" % (
            stop and stop.group(0))
    held = re.findall(r"play: city map (?:made|left) .*, frame (\d+)", said)
    if len(held) != 2 or held[0] != held[1] or held[0] == "0" or \
            "frames in us" not in said.split("play: city map left")[1]:
        return "FAILED played: the city map opened and closed at frames %s, " \
            "and then: %s" % (held, said[-300:])
    rates = [(int(a), int(b), int(c)) for a, b, c in re.findall(
        r"frames in us: (\d+), of the clock: (\d+), average (\d+)", said)]
    # Real time never runs behind the clock, but for the 3 frames that may
    # be caught up and a blank.
    fast = [r for r in rates if r[1] - r[0] > 3 * 25000 + 16667]
    # Nor far ahead: about 1,900 ms for 64 frames is usual here, in a city
    # this size. The clock allows 1,600.
    middle = sorted(r[0] for r in rates)[len(rates) // 2] if rates else 0
    if len(rates) < 5 or fast or middle > 2200000:
        return "FAILED played: pace %s" % rates
    return "played: scrolling at full speed, the menu, Tokyo, the " \
        "monster, and the city holding under its map; 64 frames in %d to %d " \
        "ms (1,600 of the clock)" % (min(r[0] for r in rates) // 1000,
                                     max(r[0] for r in rates) // 1000)


def buttons(_):
    """The buttons and menu lines that the other runs don't use."""
    items, t, menu = [], 2400, Menu()

    def press(keys, length=4, after=26):
        nonlocal t
        items.extend(["--press", "%d:%d:%s" % (t, length, keys)])
        t += length + after

    def shot(name):
        items.extend(["--shot", "%d:%s/buttons-%s.rgb555" % (t, WORK, name)])

    for key in menu.to("Speed", "Pause") + ["p"] + menu.to(
            "Speed", "Slow") + ["p"] + menu.to("Testing", "Pictures")[:-1] + [
                "left", "p"]:
        press(key)
    # Pictures is now 15 a second: one for each 4 blanks, so each of these
    # is held for exactly one picture, and moves the cursor one tile. The
    # view stays: the cursor isn't near its edge.
    for keys in ("up", "up", "left", "up", "left", "down", "right"):
        press(keys)
    # Out puts the cursor in the middle, and back is the same place. After a
    # move there, back is around the cursor too.
    for keys in ("c", "c", "c", "left", "c"):
        press(keys)
    t += 60
    for name in ("shown", "hidden", "again"):
        shot(name)
        t += 10
        press("x", after=80)
    # The city map: a picture there moves the box 8 tiles, 64 pixels here, or
    # 32 zoomed out. A goes to the box, and C leaves the view as it was.
    # The box looks the same moved to a place, by way of the map's edge, as
    # opened there. "two left" is two pictures, so that the last of all is on
    # the other of the two screens than when the map has just opened.
    for key in menu.to("Maps") + [
            "up", "far right", "two left", "map-moved", "a", "p", "a",
            "map-opened", "right", "down", "map-on", "c", "c", "p", "a", "left",
            "a", "c"]:
        if key.startswith("map"):
            shot(key)
            t += 10
        elif key.startswith("far"):
            press(key[4:], 40)
        elif key.startswith("two"):
            press(key[4:], 8)
        else:
            press(key)
    # Tokyo starts zoomed out, with the same middle.
    press("c")
    for key in menu.to("Speed", "Normal") + ["p"] + menu.to(
            "Speed", "Pause") + ["p"] + menu.to("Choose City!"):
        press(key)
    # No monster: its explosions are sprites too, and end while the view
    # follows.
    more, t = pressed(t + 40, keys_to(5))
    items.extend(more)
    t += 840
    # The menu's Follow, first zoomed out. Then the next sprite, and not. The
    # D-pad ends that.
    for key in menu.to("Testing", "Follow")[:-1]:
        press(key)
    press("a", after=260)
    press("left", after=100)
    press("c")
    for key in menu.to("Testing", "Follow")[:-1] + ["right"]:
        press(key)
    press("a", after=260)
    press("left", after=200)
    code, text, said = play("buttons",
                            items + ["--frames", str(t)])
    if code or "fatal" in said:
        return "FAILED buttons: oprun %d: %s %s" % (code, text, said[-300:])
    path = WORK + "/buttons-%s.rgb555"
    for name in ("shown", "hidden", "again", "map-moved", "map-opened",
                 "map-on"):
        png(path % name)
    asked = re.findall(r"play: request (\d+) (\d+)", said)
    want = [("1", str(places().index("deadwood.cty"))),
            ("3", "1"), ("2", "1"), ("2", "2"), ("3", "0"),
            ("1", str(places().index(5)))]
    if asked != want:
        return "FAILED buttons: requests %s, want %s" % (asked, want)
    views = [(int(x), int(y)) for x, y in
             re.findall(r"play: view (-?\d+) (-?\d+)", said)]
    zoomed = [bool(z) for z in re.findall(r"play: view \S+ \S+( zoomed)?",
                                          said)]
    # The cursor went from 110, 82 to 109, 80, and then to 108, 80. The map's
    # edge stops the zoomed-out view at 656.
    want = [(1600, 1200)] * 8 + [
        (656, 80 * 8 + 4 - 120), (1600, 1200), (656, 524), (656, 524),
        (108 * 16 + 8 - 160, 80 * 16 + 8 - 120),
        # From the city map: the cursor in the box's middle, 103, 76, and 98,
        # 76 after the box moved 32 pixels to the left.
        (656, 76 * 8 + 4 - 120), (98 * 16 + 8 - 160, 76 * 16 + 8 - 120),
        (624, 492), (60 * 8 + 4 - 160, 50 * 8 + 4 - 120)]
    if views[:17] != want or \
            zoomed[:17] != [False] * 8 + [True, False, True, True, False,
                                          True, False, True, True]:
        return "FAILED buttons: views %s %s, want %s" % (views[:17],
                                                         zoomed[:17], want)
    maps = [(int(x), int(y)) for x, y in
            re.findall(r"play: city map left for (-?\d+) (-?\d+)", said)]
    want = [(1488, 1104), (1488, 1104), (624, 492)]
    if maps != want:
        return "FAILED buttons: the city map went to %s, want %s" % (maps,
                                                                     want)
    moved, opened, on = (open(path % n, "rb").read()
                         for n in ("map-moved", "map-opened", "map-on"))
    if moved != opened or on == opened:
        return "FAILED buttons: the city map's box leaves a trail, or stays"
    # Everything twice each time, once for each screen. Then only for a move:
    # the box's 1, 1 and 2 pictures, 1 and 1, and 1, and one more after each.
    draws = [(sum("everything" in d for d in ds), len(ds)) for ds in (
        re.findall(r"play: city map drawn in \d+ us(?:, everything)?", p)
        for p in said.split("play: city map made")[1:])]
    if draws != [(2, 9), (2, 6), (2, 4)]:
        return "FAILED buttons: the city map was drawn %s times" % draws
    # The city is paused, so only the HUD's bars differ, and most of them do.
    shown, hidden, again = (open(path % n, "rb").read()
                            for n in ("shown", "hidden", "again"))
    other = [i // 320 for i in range(320 * 240)
             if shown[2 * i:2 * i + 2] != hidden[2 * i:2 * i + 2]]
    if shown != again or any(36 <= y < 208 for y in other) or \
            len(other) < 320 * 68 * 3 // 4:
        return "FAILED buttons: X doesn't hide the HUD and show it again"
    error = bar_says(path % "shown", TOOL, ("Paused", mockups.YELLOW), PRICE)
    if error:
        return "FAILED buttons: " + error
    # Where the sprites are is up to chance, and they can crash. So this looks
    # at where the view was for each place a followed sprite was logged at.
    lines = [(int(k), int(x), int(y), int(sx), int(sy), 2 if z else 1)
             for k, x, y, sx, sy, z in re.findall(
                 r"play: following type (\d+) at (-?\d+) (-?\d+), "
                 r"view (-?\d+) (-?\d+)( zoomed)?", said)]
    for kind, x, y, sx, sy, by in lines:
        right, bottom = (656, 576) if by == 2 else (1616, 1376)
        if (sx, sy) != (clamp((x + 24) // by - 160, -16, right),
                        clamp((y + 24) // by - 120, -16, bottom)):
            return "FAILED buttons: the view is at %d %d for a sprite at " \
                "%d %d" % (sx, sy, x, y)
    types = list(dict.fromkeys(line[0] for line in lines))
    if len(types) != 2 or {(li[0], li[5]) for li in lines} != {
            (types[0], 2), (types[1], 1)}:
        return "FAILED buttons: followed %s" % lines
    if "following" in said[said.rindex("play: cursor"):]:
        return "FAILED buttons: the D-pad doesn't end following"
    if len({line[1:3] for line in lines}) < 3:
        return "FAILED buttons: no followed sprite moved: %s" % lines
    return "buttons: pause, speed, pictures a second, the cursor, C, " \
        "X, the city map, Tokyo loaded zoomed out, and following types %d (zoomed out) " \
        "and %d, %d places" % (types[0], types[1], len(lines))


def chosen(_):
    """Choosing overlays on the city map."""
    keys = ["p", "a", "r", "r", "l", "l", "l", "c", "p", "a", "l", "a"]
    presses, t = [], 2400
    for key in keys:
        presses += ["--press", "%d:4:%s" % (t, key)]
        t += 40
    code, text, said = play("chosen",
                            presses + ["--frames", str(t + 600)])
    if code or "fatal" in said:
        return "FAILED chosen: oprun %d: %s %s" % (code, text, said[-300:])
    kinds = [int(k) for k in re.findall(r"play: overlay (\d+)", said)]
    # C takes the views' overlay back, and A keeps the map's.
    want = [1, 2, 1, 0, 13, 0, 13]
    if kinds != want:
        return "FAILED chosen: overlays %s, want %s" % (kinds, want)
    visits = said.split("play: city map left")
    for i, made in enumerate((6, 2)):
        frames = set(re.findall(r"city map made .*, frame (\d+)", visits[i]))
        draws = re.findall(r"city map drawn in \d+ us(, everything)?",
                           visits[i])
        if len(frames) != 1 or visits[i].count("city map made") != made or \
                draws != [", everything"] * (2 * made):
            return "FAILED chosen: visit %d to the city map: %s" % (
                i, visits[i][-600:])
    if len(visits) != 3 or "frames in us" not in visits[2]:
        return "FAILED chosen: the city didn't go on"
    return "chosen: L, R, C and A on the city map"


def menus(_):
    """Every line of the menu and what is beside it, against the design's own
    drawing, with the same map around all of them."""
    presses, wants, t, asks = [], [], 2400, []
    bits = [on for _, on in options("deadwood.cty")]
    now = {"entry": "Maps", "options": bits, "priority": 2, "paused": False}

    def press(*keys, after=30, **change):
        nonlocal t
        for key in keys:
            presses.extend(["--press", "%d:4:%s" % (t, key)])
            t += after
        now.update(change)
        if now.get("closed"):
            return
        path = "%s/menus-%d.rgb555" % (WORK, len(wants))
        presses.extend(["--shot", "%d:%s" % (t - 2, path)])
        s = mockups.Screen()
        s.px = [[None] * 320 for _ in range(240)]
        Menu.draw(s, **{k: v for k, v in now.items() if k != "closed"})
        wants.append((path, sum(s.px, []), now["entry"] == "Testing" and
                      now.get("beside")))

    def enter(key="a"):
        press(key, beside=True, at=0)

    def leave(key="c"):
        press(key, beside=False, asking=False)

    lines = [v for v in Menu.LINES if v not in Menu.DIM]
    press("p")
    for entry in lines[1:] + lines[:1] + lines[:0:-1]:
        at = lines.index(now["entry"])
        press("down" if lines[(at + 1) % 6] == entry else "up", entry=entry)
    for name in ("left", "b"):       # Left does nothing, and B closes
        press(name, closed=name == "b")
    now["closed"], opened = False, len(wants)
    press("p", after=40)             # where it was left: Disasters
    enter()
    for n in list(range(1, 6)) + [0, 5]:
        press("up" if n == 5 and now["at"] == 0 else "down", at=n)
    for n in range(5, -1, -1):
        press("a", asking=True, yes=0)
        press("down", yes=1)
        press("down", yes=0)         # round the end
        if n % 3 == 0:
            press("up", yes=1)
            press("b" if n else "c", asking=False)
        else:
            press("a", asking=False)           # No way!
        if n:
            press("up", at=n - 1)
    press("a", "a", "a", "c", asking=False)    # twice: No way! is first
    leave()
    press("down", entry="Options")
    enter("right")
    for n in range(8):
        for _ in range(2 if n % 3 else 1):
            bits = bits[:]
            bits[n] ^= 1
            asks.append((9, 2 * n + bits[n]))
            press("a", options=bits)
        press("down", at=(n + 1) % 8)
    leave("b")
    press("down", entry="Speed")
    enter()
    for n in range(5):
        asks.append((2, 4 - n))
        press("a", priority=4 - n)
        press("down", at=n + 1)
    for paused in (True, False):
        asks.append((3, int(paused)))
        press("a", paused=paused)
    leave()
    press("down", "down", entry="Testing")
    # What moves in Deadwood now is up to chance, so its name isn't looked at.
    now["tests"] = "", "30/20", "Off"
    enter()
    press("down", at=1)
    for key, rate in (("a", "20/20"), ("right", "30/15"), ("left", "20/20"),
                      ("left", "30/20"), ("left", "15/15"), ("a", "30/20")):
        press(key, tests=("", rate, "Off"))
    press("down", at=2)
    for key, on in (("a", "On"), ("left", "Off")):
        press(key, tests=("", "30/20", on))
    press("down", at=0)
    press("up", at=2)
    press("p", closed=True)
    # Taps of 2 blanks, which the longest drawing mustn't miss. At Super Slow
    # it is half a second to the next frame, but the menu opens at once.
    t += 12                          # early in that time
    for key in Menu("Testing").to("Options")[:-1] + ["a", "down", "a", "p"]:
        presses.extend(["--press", "%d:2:%s" % (t, key)])
        t += 12
    asks.append((9, 2 + (1 - bits[1])))
    t += 300
    code, text, said = play("menus", presses + ["--frames", str(t)])
    asked = [(int(k), int(a)) for k, a in re.findall(
        r"play: request (\d+) (\d+)", said)][1:]
    if code or "fatal" in said or asked != asks:
        return "FAILED menus: oprun %d: requests %s, want %s" % (
            code, asked, asks)
    around = {}
    for n, (path, want, times) in enumerate(wants):
        if n == opened:              # the city went on in between
            around = {}
        data = struct.unpack(">76800H", open(path, "rb").read())
        png(path)
        wrong = 0
        for i, (a, b) in enumerate(zip(data, want)):
            if b is None:            # the map, the same in every picture
                wrong += around.setdefault(i, a) != a
            elif times and i % 320 >= 210 and not (
                    Y_RATE <= i // 320 < Y_RATE + 32):
                wrong += a not in (mockups.PANEL, mockups.SELECT, mockups.EDGE,
                                   mockups.GREEN, b)
            else:
                wrong += a != b
        if wrong:
            return "FAILED menus: %s: %d pixels differ" % (path, wrong)
    held = re.findall(r"play: menu (open|left), frame (\d+)", said)
    if [h for h, _ in held] != ["open", "left"] * 3 or any(
            held[i][1] != held[i + 1][1] for i in (0, 2, 4)) or \
            not int(held[0][1]) < int(held[2][1]) < int(held[4][1]):
        return "FAILED menus: the city didn't hold and go on: %s" % held
    whole, lines = ([int(v) for v in re.findall(
        r"play: menu drawn in (\d+) us%s\n" % end, said)]
        for end in (", everything", ""))
    return "menus: %d pictures of the menu are the design's, opened in %d us " \
        "at most and a line in %d" % (len(wants), max(whole), max(lines))


# The rows of Pictures and Figures, beside Testing.
Y_RATE = 190 - 16 * len(Menu.TESTS) + 6 + 16


def settings(_):
    """Everything the menu sets, and a disaster, at the frames where the city
    got it. The original does the same there. At the end its tiles stand
    still: Animation is off."""
    presses, t, menu = [], 900, Menu()
    for what in ([("Options", o) for o, _ in mockups.OPTIONS] +
                 [("Speed", "Pause"), ("Options", "Auto Budget"),
                  ("Speed", "Pause"), ("Speed", "Super Slow"),
                  ("Speed", "Slow"), ("Speed", "Super Fast"),
                  ("Disasters", "Flood"), ("Speed", "Fast"),
                  ("Speed", "Normal"), ("Disasters", "Fire"),
                  ("Options", "Disasters")]):
        keys = menu.to(*what) + (["p"] if what[0] != "Disasters" else [])
        for key in keys:
            presses += ["--press", "%d:4:%s" % (t, key)]
            # The menu is there once the frame that runs has ended.
            t += 36 if key == "p" else 12
    place, seed, frame, tick = "deadwood.cty", 9, 1500, 3
    line = "%d %d %d 16 48 %d 4 0 0" % (places().index(place), seed, frame,
                                        tick)
    code, text, said = opera("settings", disc("settings", line), presses + [
        "--frames", "20000", "--until", "play: held"])
    asked = [tuple(int(v) for v in m) for m in re.findall(
        r"play: (?:request|tool) (\d+) (\d+),? frame (\d+)", said)]
    words = {2: lambda a: "priority %d" % a,
             3: lambda a: "pause" if a else "resume",
             4: lambda a: "disaster " + DISASTERS[a],
             9: lambda a: "option %s %d" % (options(place)[a // 2][0], a % 2)}
    events = [(f, words[k](a)) for k, a, f in asked if k in words]
    kinds = [k for k, _, _ in asked if k in words]
    want = [9] * 8 + [3, 9, 3, 2, 2, 2, 4, 2, 2, 4, 9]
    if code or kinds != want or len({f for f, _ in events}) < 15:
        return "FAILED settings: oprun %d, %s: %s" % (code, events, said[-300:])
    state, calls, d = original("settings", place, seed, frame, events)
    m = re.search(r"play: state (\w+) calls (\w+) frame (\d+)", said)
    got = m.group(1).zfill(8), m.group(2).zfill(8), int(m.group(3))
    if got != (state, calls, frame):
        return "FAILED settings: state, calls, frame: 3DO %s, original %s" % (
            got, (state, calls, frame))
    return "settings: %d settings and disasters from the menu, state %s, " \
        "calls %s" % (len(events), state, calls)


def still(_):
    """With Animation off the tiles stand still, and with it on they move."""
    menu, t = Menu(), 2400
    presses, shots = [], []
    # What the city itself does still shows, so not every picture is the same.
    for turn in range(2):
        if turn:
            for key in menu.to("Options", "Animation") + ["p"]:
                presses += ["--press", "%d:4:%s" % (t, key)]
                t += 16
        t += 60
        for i in range(6):
            shots.append("%s/still-%d.rgb555" % (WORK, len(shots)))
            presses += ["--shot", "%d:%s" % (t, shots[-1])]
            t += 7
    code, text, said = play("still", presses + ["--frames", str(t + 60)],
                            place="kobe.cty")
    data = [open(s, "rb").read() for s in shots]
    sizes = [sum(a[i:i + 2] != b[i:i + 2] for i in range(0, len(a), 2))
             for a, b in zip(data, data[1:])]
    if code or "fatal" in said or min(sizes[:5]) < 200 or sorted(sizes[6:])[2] > 0:
        return "FAILED still: oprun %d, pixels that changed: %s" % (code, sizes)
    return "still: %s pixels changed, and with Animation off %s" % (
        sizes[:5], sizes[6:])


EVERYWHERE = 4                       # runs, which each take a part


def everywhere(nth):
    """Every city, scenario and level starts and runs, one after another."""
    want = [(p, 0) for p in places() if p]
    # The first game is a new city too, at each of the levels. The level stays
    # as it was left, so R goes on from there.
    first = nth % 3
    want = want[nth::EVERYWHERE] + [(0, (first + i) % 3) for i in (1, 2, 3)]
    presses, t, menu = [], 2400, Menu()
    for place, _ in want:
        more, t = pressed(t, menu.to("Choose City!") + (keys_to(place) if place else
                                           ["r", "a"]))
        presses += more
        t += 300
    # The first pictures after the choice: the Start screen, and then no map,
    # or bare ground, behind "Loading".
    last = 760 + 16 * first
    early = ["%s/everywhere-%d-%d.rgb555" % (WORK, nth, i) for i in range(12)]
    for i, path in enumerate(early):
        presses += ["--shot", "%d:%s" % (last + 1 + i, path)]
    code, text, said = play("everywhere-%d" % nth,
                            presses + ["--frames", str(t)], place=0,
                            level=first)
    parts = re.split(r"play: request 1 (\d+)", said)
    asked = [int(v) for v in parts[1::2]]
    ground = {0} | {p for r in ORIGINAL.tiles[:16] for p in r}
    s = mockups.Screen()
    mockups.start(s, ORIGINAL, 0, first, None)
    came = 0
    for path in early:
        data = struct.unpack(">76800H", open(path, "rb").read())
        if data == tuple(sum(s.px, [])):
            continue
        came += 1
        # Not the cursor in the middle, nor the bar.
        if not {data[y * 320 + x] for y in range(200) for x in range(320)
                if abs(x - 160) > 20 or abs(y - 120) > 20} <= ground:
            png(path)
            return "FAILED everywhere: %s has more than bare ground" % path
    if came < 4:
        return "FAILED everywhere: the first city came too late to see"
    # A new city's funds are its level's.
    funds = [int(v) for v in re.findall(r"play: started with (-?\d+)", said)]
    new = [20000 // 2 ** n for p, n in [(0, first)] + want if p == 0]
    if funds[:1] + funds[-3:] != new:
        return "FAILED everywhere: funds %s, want %s" % (funds, new)
    # The others are asked for with it too, and take no notice.
    want = [places().index(p) + 256 * (first if p else n) for p, n in [(0, first)] + want]
    if code or asked != want or "fatal" in said or not all(
            "frames in us" in p for p in parts[2::2]):
        return "FAILED everywhere: oprun %d, places %s, want %s: %s" % (
            code, asked, want, said[-300:])
    return "everywhere, part %d: %d places and the 3 levels, one after " \
        "another" % (nth + 1, len(want) - 4)


def begin(_):
    """The title, the Start screen, its list and the briefings, each against the
    design's own drawing of it, before a game and with one behind them."""
    presses, wants, t = [], [], 700
    row = city = level = 0
    cities = [c + ".cty" for c, _ in mockups.CITIES]
    if places()[:24] != cities or places()[24:] != list(range(1, 9)) + [0]:
        return "FAILED begin: live.c's places aren't in the screens' order"

    def shot(f, *args, **kw):
        s = mockups.Screen()
        f(s, ORIGINAL, *args, **kw)
        path = "%s/begin-%d.rgb555" % (WORK, len(wants))
        presses.extend(["--shot", "%d:%s" % (t, path)])
        wants.append((path, b"".join(struct.pack(">320H", *r) for r in s.px)))

    def press(key, after=50):
        nonlocal t
        presses.extend(["--press", "%d:4:%s" % (t + 2, key)])
        t += after

    def start(back):
        shot(mockups.start, row, level,
             "res/snro.%d" % ((row - 1) * 111) if row > 1 else None, back)

    def every(back):
        """All of it once, and back where it was."""
        nonlocal row, city, level
        for key in ["r"] * 3 + ["l"] * 4 + ["down"] * 10 + ["up", "down"]:
            press(key)
            if key in "lr":
                level = (level + (1 if key == "r" else -1)) % 3
            else:
                row = (row + (1 if key == "down" else -1)) % 10
            start(back)
        press("b")                   # before a game it does nothing
        if not back:
            start(back)

    def listed():
        shot(mockups.load, city)

    shot(mockups.title)
    press("a")
    shot(mockups.title)
    press("p")
    start(False)
    every(False)
    press("down")
    row = 1
    press("a")
    listed()
    for key in ["down"] * 24 + ["up", "left", "right", "right", "down", "left"]:
        press(key)
        city = (city + {"down": 1, "up": -1, "left": -12, "right": 12}[key]) % 24
        listed()
    press("b")
    start(False)
    for n in range(1, 9):
        press("down")
        row = n + 1
        press("a", 60)
        shot(mockups.briefing, n)
        press("c" if n % 2 else "b")
        start(False)
    # A and then away before the map is there: no briefing.
    press("up", 3)
    press("a", 3)
    press("down", 80)
    start(False)
    press("up")
    row -= 1
    # In play: opened twice, the second time to leave with B.
    press("a", 60)
    press("a", 500)
    game = places().index(row - 1) + 256 * level
    # A again before the Start screen shows, and just after, starts nothing.
    for key in Menu().to("Choose City!")[:-1]:
        press(key, 30)
    press("a", 12)
    press("a", 10)
    press("a", 60)
    row = 0
    start(True)
    every(True)
    t += 300
    code, text, said = opera("begin", disc("begin", None),
                             presses + ["--frames", str(t)])
    asked = re.findall(r"play: request (\d+) (\d+)", said)
    if code or "fatal" in said or asked != [
            ("1", str(game))]:
        return "FAILED begin: oprun %d, requests %s: %s %s" % (
            code, asked, text, said[-300:])
    for path, want in wants:
        data = open(path, "rb").read()
        if data != want:
            png(path)
            return "FAILED begin: %s isn't the design's: %d pixels differ" % (
                path, sum(data[i:i + 2] != want[i:i + 2]
                          for i in range(0, len(want), 2)))
    left = re.search(r"play: start screen left, frame (\d+)", said)
    if not left or "frames in us" not in said[left.end():]:
        return "FAILED begin: the game didn't go on: %s" % said[-300:]
    longest = max(int(v) for v in re.findall(
        r"play: screen \d drawn in (\d+) us", said))
    if longest > 33000:
        return "FAILED begin: a screen took %d us" % longest
    return "begin: %d pictures of the title, Start, the cities and the " \
        "briefings are the design's, the longest in %d us" % (len(wants),
                                                              longest)


def unreadable(_):
    """Bern's file is gone, and Tokyo's and Kobe's are short: the screen says
    so, and A starts nothing. The city behind it goes on."""
    def change(d):
        res = d + "/ref/micropolis-activity/res/"
        os.remove(res + "snro.444")
        for path in (res + "snro.555",
                     d + "/ref/micropolis-activity/cities/kobe.cty"):
            data = open(path, "rb").read()
            open(path, "wb").write(data[:20000])

    presses, wants = [], []
    t = 2400
    city = Menu().to("Choose City!")
    for keys, f, args, name in (
            (city + keys_to(4)[:-1], mockups.start, (5, 0, None, True),
             "Bern"),
            (["down", "a"], mockups.start, (6, 0, None, True), "Tokyo"),
            (["b", "p", "a"] + keys_to("kobe.cty"), mockups.load,
             (11, None, False), "Kobe"), (["b", "b"], None, None, None)):
        more, t = pressed(t, keys)
        presses += more
        if f:
            t += 60
            path = "%s/unreadable-%s.rgb555" % (WORK, name)
            presses += ["--shot", "%d:%s" % (t, path)]
            s = mockups.Screen()
            f(s, ORIGINAL, *args, error="Can't read " + name)
            wants.append((path, b"".join(struct.pack(">320H", *r)
                                         for r in s.px)))
            t += 10
    code, text, said = play("unreadable", presses + ["--frames", str(t + 400)],
                            change)
    asked = re.findall(r"play: request 1 (\d+)", said)
    bad = [int(v) for v in re.findall(r"play: can't read place (\d+)", said)]
    # Once when it was chosen, and again for A.
    want = [places().index(p) for p in (4, 4, 5, 5, "kobe.cty", "kobe.cty")]
    if code or bad != want or asked != [str(places().index("deadwood.cty"))] \
            or "fatal" in said or "frames in us" not in said[said.rindex(
                "play: start screen left"):]:
        return "FAILED unreadable: oprun %d, %s, want %s, started %s: %s" % (
            code, bad, want, asked, said[-300:])
    for path, want in wants:
        if open(path, "rb").read() != want:
            png(path)
            return "FAILED unreadable: %s isn't the design's" % path
    return "unreadable: three bad files refused, and the city goes on"


def stopped(_):
    """The Start screen's picture is gone, so there is nothing to show."""
    shot = WORK + "/stopped.rgb555"
    code, text, said = opera("stopped", disc(
        "stopped", None, lambda d: os.remove(d + "/m1/start.pic")),
        ["--press", "700:4:p", "--frames", "1400", "--last-shot", shot])
    png(shot)
    error = bar_says(shot, ("Stopped: can't read the disc", mockups.RED),
                     NOTHING, NOTHING)
    if code or error or "play: fatal: can't read the disc" not in said:
        return "FAILED stopped: oprun %d: %s %s" % (code, error, said[-300:])
    return "stopped: with a picture missing, the bottom bar says why"


def main():
    global CORE
    CORE = sys.argv[1]
    only = sys.argv[2:]
    shutil.rmtree(WORK, ignore_errors=True)
    os.makedirs(WORK)
    failed = 0
    jobs = [(case, c) for c in CASES if not only or c[0] in only]
    jobs += [(replayed, p) for p in inputcheck.scripts()
             if not only or "replay" in only]
    jobs += [(player, n) for n in SESSIONS if not only or n in only]
    if not only or "restarted" in only:
        jobs.append((restarted, None))
    if not only or "chalk-map" in only:
        jobs.append((chalk_map, None))
    if not only or "picked" in only:
        jobs.append((picked, None))
    if not only or "follows" in only:
        jobs.append((follows, None))
    if not only or "lost" in only:
        jobs.append((lost, None))
    if not only or "won" in only:
        jobs += [(won, 1), (won, 0), (dropped, "b"), (dropped, "p")]
    if not only or "played" in only:
        jobs.append((played, None))
    if not only or "buttons" in only:
        jobs.append((buttons, None))
    if not only or "chosen" in only:
        jobs.append((chosen, None))
    if not only or "everywhere" in only:
        jobs += [(everywhere, n) for n in range(EVERYWHERE)]
    if not only or "begin" in only:
        jobs.append((begin, None))
    for job in (menus, settings, still):
        if not only or job.__name__ in only:
            jobs.append((job, None))
    if not only or "stopped" in only:
        jobs.append((stopped, None))
    if not only or "unreadable" in only:
        jobs.append((unreadable, None))
    if len(jobs) < len(only) or not jobs:
        sys.exit("playcheck.py: no such case in %s" % only)
    with concurrent.futures.ThreadPoolExecutor(
            min(8, os.cpu_count() or 4)) as pool:
        for f in [pool.submit(j, a) for j, a in jobs]:
            text = f.result()
            print(text, flush=True)
            failed += text.startswith("FAILED")
    print("play: %s" % ("%d FAILED" % failed if failed else "OK"))
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
