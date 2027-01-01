#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""M1b interface mockups: every screen at 320x240, in the 3DO's colours.

Draws with the original's tiles, icons and strings (from REF, the
micropolis-activity directory), a real city's map, funds, date, tax and
histories, and the font in font.py. Numbers no city file holds (the
evaluation's, the funding requests, save sizes, free space) are made-up
samples.

Text that leaves the safe area, or the box it belongs in, stops the
program, so a finished run shows that what was drawn fits. The run then
also tries the strings the pictures don't show: every notice in
micropolis.tcl, and every line of stri.202, 219, 301 and 356, tool name
and map title. "fit" does only that.

Usage: mockups.py REF OUTDIR     pictures, OUTDIR/<name>.png and .rgb555
       mockups.py REF OUTDIR fit  the string check only
Standard library only.
"""
import os
import re
import struct
import sys
import zlib

import font

W, H = 320, 240
# Safe area. Measured on the owner's CRT: about 6 px lost at the top, 8
# to 10 at the left, 12 at the bottom (M0a), and 18 at the right (a "0"
# ending at x 303 was cut off, PR #27). The margins add a few pixels.
SX0, SY0, SX1, SY1 = 16, 12, 296, 224
CX = (SX0 + SX1) // 2           # the middle of what the set shows


def rgb(h):
    h = h.lstrip("#")
    n = len(h) // 3
    v = [int(h[i * n:i * n + 2].ljust(2, "0"), 16) >> 3 for i in range(3)]
    return v[0] << 10 | v[1] << 5 | v[2]


PANEL = rgb("182038")
EDGE = rgb("5868a0")
FIELD = rgb("0c1020")
WHITE = rgb("f0f0f0")
GREY = rgb("a0a8b8")
DIM = rgb("687088")
YELLOW = rgb("f8d850")
GREEN = rgb("60e070")
RED = rgb("ff6058")
BLUE = rgb("80a0ff")
BLACK = rgb("080808")
SELECT = rgb("3850a8")


class Screen:
    def __init__(self):
        self.px = [[0] * W for _ in range(H)]

    def fill(self, x, y, w, h, c):
        for j in range(max(y, 0), min(y + h, H)):
            for i in range(max(x, 0), min(x + w, W)):
                self.px[j][i] = c

    def frame(self, x, y, w, h, c, t=2):
        self.fill(x, y, w, t, c)
        self.fill(x, y + h - t, w, t, c)
        self.fill(x, y, t, h, c)
        self.fill(x + w - t, y, t, h, c)

    def panel(self, x, y, w, h):
        self.fill(x, y, w, h, PANEL)
        self.frame(x, y, w, h, EDGE)

    def shade(self):
        """Half brightness: one black translucent cel over the screen."""
        for r in self.px:
            for i, p in enumerate(r):
                r[i] = (p >> 1) & 0x3def

    def glass(self, x, y, w, h, c, eighths):
        """A see-through panel: the picture at eighths/8 plus the panel
        colour at the rest, each channel rounded down. At 2/8 the cel
        engine gives exactly this picture in Opera (spike/hudblend)."""
        for j in range(y, y + h):
            for i in range(x, x + w):
                p = self.px[j][i]
                v = 0
                for k in (10, 5, 0):
                    v |= (((p >> k & 31) * eighths >> 3)
                          + ((c >> k & 31) * (8 - eighths) >> 3)) << k
                self.px[j][i] = v

    def text(self, x, y, s, c=WHITE, right=None):
        """Draws s at (x, y). right: the column it must end before."""
        w = font.width(s)
        right = SX1 if right is None else right
        if x < SX0 or y < SY0 or x + w > min(right, SX1) or y + 9 > SY1:
            raise ValueError("%r at (%d,%d), %d px wide, does not fit"
                             % (s, x, y, w))
        for ch in s:
            g = font.GLYPHS[ch]
            for j, row in enumerate(g):
                for i, b in enumerate(row):
                    if b:
                        self.px[y + j][x + i] = c
            x += len(g[0]) + 1

    def textr(self, x, y, s, c=WHITE):
        self.text(x - font.width(s), y, s, c)

    def textc(self, x, y, s, c=WHITE):
        self.text(x - font.width(s) // 2, y, s, c)

    def image(self, x, y, img):
        for j, row in enumerate(img):
            for i, p in enumerate(row):
                if p is not None and 0 <= y + j < H and 0 <= x + i < W:
                    self.px[y + j][x + i] = p


# ---- the original's data ----

def xpm(path):
    q = re.findall(r'"([^"]*)"', open(path, encoding="latin-1").read())
    w, h, n, cpp = [int(v) for v in q[0].split()[:4]]
    col = {}
    for line in q[1:1 + n]:
        m = re.search(r"\bc\s+(\S+)", line[cpp:])
        v = m.group(1)
        col[line[:cpp]] = rgb(v) if v[0] == "#" else None
    return [[col[r[i * cpp:(i + 1) * cpp]] for i in range(w)]
            for r in q[1 + n:1 + n + h]]


def is_grey(p):
    return p is not None and p >> 10 == p >> 5 & 31 == p & 31


STIPPLE = 0x4e73                # between the greys the icons draw with


def smooth(img):
    """An icon without its dotted greys. Pixels that alternate one by one
    are close to composite video's colour frequency, so a TV shows them
    as rainbows (seen on the FZ-1). Two patterns go: the black and white
    checkerboard behind every picture becomes STIPPLE, and any other row
    of four or more pixels that alternates between two greys becomes
    their average. Coloured pixels stay as they are."""
    w, h = len(img[0]), len(img)
    out = [list(r) for r in img]
    bw = {0, 0x7fff}
    flat = set()
    for y in range(h - 1):
        for x in range(w - 1):
            a, b = img[y][x], img[y][x + 1]
            if {a, b} == bw and img[y + 1][x] == b and img[y + 1][x + 1] == a:
                flat |= {(x, y), (x + 1, y), (x, y + 1), (x + 1, y + 1)}
    # The checkerboard's last dots, where the picture cuts it off: next
    # to it, and touching no pixel of their own colour.
    for x, y in [(x, y) for y in range(h) for x in range(w)
                 if img[y][x] in bw and (x, y) not in flat]:
        near = [(i, j) for i, j in ((x - 1, y), (x + 1, y), (x, y - 1),
                                    (x, y + 1)) if 0 <= i < w and 0 <= j < h]
        if (any(q in flat for q in near)
                and all(img[j][i] != img[y][x] for i, j in near)):
            out[y][x] = -1
    for y in range(h):
        for x in range(w):
            if (x, y) in flat or out[y][x] == -1:
                out[y][x] = STIPPLE
    for y in range(h):
        x = 0
        while x < w - 1:
            a, b = img[y][x], img[y][x + 1]
            n = x
            while (n < w and img[y][n] == (b if n - x & 1 else a)
                   and (n, y) not in flat):
                n += 1
            if n - x >= 4 and a != b and is_grey(a) and is_grey(b):
                v = ((a & 31) + (b & 31)) // 2
                for i in range(x, n):
                    out[y][i] = v << 10 | v << 5 | v
                x = n
            else:
                x += 1
    return out


class City:
    def __init__(self, path):
        d = open(path, "rb").read()
        assert len(d) == 27120, path
        v = struct.unpack(">13560h", d)
        self.hist = [v[i * 240:(i + 1) * 240] for i in range(6)]
        misc = v[1440:1560]
        self.valves = misc[5:8]
        t = misc[8] << 16 | misc[9] & 0xffff
        self.year = 1900 + t // 48
        self.month = (t % 48) >> 2
        self.funds = misc[50] << 16 | misc[51] & 0xffff
        self.tax = misc[56]
        self.map = [c & 0xffff for c in v[1560:]]

    def tile(self, x, y):
        t = self.map[x * 100 + y] & 1023
        return t - 960 if t >= 960 else t


def braces(s, i):
    """The Tcl word at s[i]: {...} or "...". Returns (text, end)."""
    if s[i] == '"':
        j = s.index('"', i + 1)
        return s[i + 1:j], j + 1
    depth = 0
    for j in range(i, len(s)):
        depth += {"{": 1, "}": -1}.get(s[j], 0)
        if depth == 0:
            return s[i + 1:j], j + 1
    raise ValueError("unbalanced braces")


class Original:
    def __init__(self, ref):
        self.ref = ref
        self.tiles = xpm(os.path.join(ref, "images", "tiles.xpm"))
        self.mini = []
        for t in range(960):
            sub = []
            for qy in (0, 8):
                for qx in (0, 8):
                    s = [0, 0, 0]
                    for y in range(8):
                        for x in range(8):
                            p = self.tiles[t * 16 + qy + y][qx + x]
                            for k in range(3):
                                s[k] += p >> (10 - 5 * k) & 31
                    sub.append((s[0] // 64) << 10 | (s[1] // 64) << 5
                               | s[2] // 64)
            self.mini.append(sub)
        tcl = open(os.path.join(ref, "res", "micropolis.tcl")).read()
        self.messages = {}
        for m in re.finditer(r"^Message (\d+) (#\w+) \{([^}]*)\} \\\n", tcl,
                             re.M):
            body, _ = braces(tcl, m.end())
            body = body.replace("\\\n", " ")
            paras = [" ".join(p.split()) for p in re.split(r"\n\s*\n", body)]
            self.messages[int(m.group(1))] = (
                rgb(m.group(2)), m.group(3), [p for p in paras if p], body)
        i = tcl.index("set ToolInfo ") + len("set ToolInfo ")
        self.tools = re.findall(r"\{\s*\{an?\}\s*\{([^}]*)\}\s*\{([^}]*)\}\}",
                                braces(tcl, i)[0])
        i = tcl.index("set MapTitles ") + len("set MapTitles ")
        self.maptitles = re.findall(r"\{([^}]*)\}", braces(tcl, i)[0])
        body = braces(tcl, tcl.index("{", tcl.index("proc UIDisaster {win")
                                     + len("proc UIDisaster {win cmd action} ")))[0]
        self.question = re.search(
            r'"([^"]*)" \\\n\s*"([^"]*) \$action" \\\n\s*"\{([^}]*)\}[^"]*"'
            r' \\\n\s*"" \\\n\s*"\{([^}]*)\}', body).groups()
        self.question = (*self.question[:2], self.question[2:])
        head = open(os.path.join(ref, "res", "whead.tcl")).read()
        self.actions = dict(re.findall(
            r'-label \{(.*)\}\\\n\s*-command "UIDisaster .* \\"(.*)\\""', head))

    def stri(self, n):
        p = os.path.join(self.ref, "res", "stri.%d" % n)
        return open(p).read().split("\n")

    def icon(self, name, hi=False):
        return xpm(os.path.join(self.ref, "images",
                                name + ("hi" if hi else "") + ".xpm"))

    def city(self, name):
        return City(os.path.join(self.ref, name))


# ---- shared pieces ----

MONTHS = "Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec".split()


def dollars(n):
    return "${:,}".format(n)


def draw_map(s, o, city, sx, sy):
    for y in range(H):
        for x in range(W):
            mx, my = sx + x, sy + y
            t = city.tile(mx >> 4, my >> 4)
            s.px[y][x] = o.tiles[t * 16 + (my & 15)][mx & 15]


def draw_mini(s, o, city, x0, y0, scale):
    for x in range(120):
        for y in range(100):
            m = o.mini[city.tile(x, y)]
            if scale == 1:
                s.px[y0 + y][x0 + x] = m[0]
            else:
                for k in range(4):
                    s.px[y0 + 2 * y + (k >> 1)][x0 + 2 * x + (k & 1)] = m[k]


def keys(s, y, items, x=None):
    """A row of button hints: (button, what it does)."""
    x = SX0 if x is None else x
    for b, what in items:
        w = font.width(b) + 6
        s.fill(x, y - 2, w, 12, GREY)
        s.text(x + 3, y, b, BLACK)
        x += w + 4
        if what:
            s.text(x, y, what, GREY)
            x += font.width(what) + 10


def valves(s, city, x, y):
    """The demand gauge: R, C and I bars up or down from the middle,
    from the original's UISetDemand steps (-15 to 15)."""
    for i, (v, c, l) in enumerate(zip(city.valves, (GREEN, BLUE, YELLOW),
                                      "RCI")):
        n = int(max(-1500, min(1500, v)) / 100)
        h = (abs(n) * 9 + 14) // 15
        s.text(x + i * 20, y + 5, l, c)
        s.fill(x + i * 20 + 9, y, 6, 19, FIELD)
        if n > 0:
            s.fill(x + i * 20 + 9, y + 9 - h, 6, h, c)
        elif n < 0:
            s.fill(x + i * 20 + 9, y + 10, 6, h, c)
        s.fill(x + i * 20 + 9, y + 9, 6, 1, WHITE)


def hud(s, city, left, right="", colour=WHITE, glass=2, name="Kamakura",
        middle=""):
    """middle: in the bottom bar too, such as "Paused" (not in the pictures).
    glass: how much of the map shows through the bars, in eighths.
    The owner chose 2, a quarter; 0 is for spike/hudblend."""
    s.glass(0, 0, W, 34, PANEL, glass)
    s.fill(0, 34, W, 2, EDGE)
    s.text(SX0, 12, "%s %d" % (MONTHS[city.month], city.year))
    s.text(SX0, 23, "Funds: " + dollars(city.funds), YELLOW)
    s.text(150, 12, name)
    s.text(150, 23, "Tax Rate: %d%%" % city.tax, GREY)
    valves(s, city, 240, 13)
    s.fill(0, 208, W, 2, EDGE)
    s.glass(0, 210, W, 30, PANEL, glass)
    s.text(SX0, 214, left, colour)
    s.textc(CX, 214, middle, YELLOW)
    if right:
        s.textr(SX1, 214, right, YELLOW)


def cursor(s, x, y, tiles):
    s.frame(x - 2, y - 2, tiles * 16 + 4, tiles * 16 + 4, BLACK, 1)
    s.frame(x - 1, y - 1, tiles * 16 + 2, tiles * 16 + 2, WHITE, 2)


VIEW = (44 * 16, 40 * 16)


def notice(s, o, num, x, y, w, extra=None):
    """One of the original's notices. Returns its height."""
    colour, title, paras, _ = o.messages[num]
    lines = []
    for p in paras:
        if lines:
            lines.append("")
        lines += font.wrap(p, w - 20)
    h = 26 + sum(6 if not l else 11 for l in lines) + (18 if extra else 4)
    if y is None:
        y = SY0 + (SY1 - SY0 - h) // 2
    s.panel(x, y, w, h)
    s.fill(x + 2, y + 2, w - 4, 15, colour)
    s.text(x + 10, y + 5, title, BLACK, x + w - 8)
    ty = y + 24
    for l in lines:
        if l:
            s.text(x + 10, ty, l, WHITE, x + w - 8)
        ty += 11 if l else 6
    if extra:
        keys(s, y + h - 14, extra, x + 10)
    return h


# ---- the screens ----

SCENARIO_FILES = {1: 111, 2: 222, 3: 333, 4: 444, 5: 555, 6: 666, 7: 777,
                  8: 888}


def logo(o):
    """The green lettering of the original's start window, about 1.7
    times smaller: rows of colours, None around the letters."""
    bg = xpm(os.path.join(o.ref, "images", "background-micropolis.xpm"))
    x0, y0, x1, y1, w = 14, 56, 490, 172, 272
    k = (x1 - x0) / w

    def pixel(x, y):
        # Average the green pixels of the 3x3 around the source point.
        # That also removes the original's dither dots.
        cx, cy = int(x0 + (x + .5) * k), int(y0 + (y + .5) * k)
        near = []
        for j in (-1, 0, 1):
            for i in (-1, 0, 1):
                p = bg[cy + j][cx + i]
                c = (p >> 10 & 31, p >> 5 & 31, p & 31)
                green = c[1] > c[2] + 1 and c[1] > c[0] + 1
                if green:
                    near.append(c)
                if i == j == 0:
                    inside = green
        if len(near) < (2 if inside else 5):
            return None
        r, g, b = [sum(c[n] for c in near) // len(near) for n in range(3)]
        return r << 10 | g << 5 | b
    return [[pixel(x, y) for x in range(w)] for y in range(int((y1 - y0) / k))]


def title(s, o):
    draw_map(s, o, o.city("cities/happisle.cty"), 40 * 16, 3 * 16)
    art = logo(o)
    x0, y0 = CX - len(art[0]) // 2 - 1, 18
    edge = [[None if p is None else BLACK for p in r] for r in art]
    # A 2 px outline, carried 2 px down and right as a shadow.
    for d in range(3):
        for j in range(-2, 3):
            for i in range(-2, 3):
                if i * i + j * j <= 6:
                    s.image(x0 + i + d, y0 + j + d, edge)
    s.image(x0, y0, art)
    s.fill(0, 180, W, 2, EDGE)
    s.glass(0, 182, W, 58, PANEL, 2)
    x = CX - (font.width("Press P to start") + 14) // 2
    s.text(x, 192, "Press")
    x += font.width("Press") + 6
    keys(s, 192, (("P", ""),), x)
    s.text(x + font.width("P") + 12, 192, "to start")
    s.textc(CX, 211, "Copyright 1989-2007 Electronic Arts Inc.", GREY)


# The rows of the Start screen: where each begins.
START_ROWS = [33, 46] + [76 + 13 * i for i in range(8)]
MINI = 176, 33                  # the small map
LEVELS = [155 + 13 * i for i in range(3)]
ERROR_Y = 194


def start(s, o, pick=2, level=0, city="res/snro.111", back=False, error=""):
    """pick: the chosen row, or None. level: the marked one, or None for all.
    city: the small map's, or None. back: a game waits behind it. error: what
    went wrong."""
    s.fill(0, 0, W, H, PANEL)
    s.text(SX0, 14, "Micropolis", YELLOW)
    s.fill(SX0, 26, SX1 - SX0, 1, EDGE)
    s.text(SX0, 63, "Scenarios", GREY)
    for i, y in enumerate(START_ROWS):
        if i == pick:
            s.fill(SX0, y - 2, 152, 13, SELECT)
        if i < 2:
            s.text(SX0 + 4, y, ("Generate New City", "Load City")[i])
            continue
        place, year = o.messages[i - 1][1].rsplit(None, 1)
        place = place.split(",")[0].title().replace(" De ", " de ")
        s.text(SX0 + 4, y, place, WHITE, SX0 + 120)
        s.textr(SX0 + 148, y, year, YELLOW if i == pick else GREY)
    if city:
        draw_mini(s, o, o.city(city), *MINI, 1)
    s.frame(174, 31, 124 - 2, 104, EDGE)
    s.text(176, 142, "Level", GREY)
    for i, l in enumerate(("Easy", "Medium", "Hard")):
        s.text(184, LEVELS[i], l, WHITE if level in (i, None) else DIM)
        if level in (i, None):
            s.fill(176, LEVELS[i] + 2, 4, 4, YELLOW)
    s.text(SX0, ERROR_Y, error, RED)
    keys(s, 212, (("A", "Choose"), ("L", ""), ("R", "Level")) +
         ((("B", "Back"),) if back else ()))


# The original's cities, as the Load City screen lists them. It knows them by
# their files' names only.
CITIES = (("about", "About"), ("badnews", "Bad News"),
          ("bluebird", "Bluebird"), ("bruce", "Bruce"),
          ("deadwood", "Deadwood"), ("finnigan", "Finnigan"),
          ("freds", "Fred's"), ("haight", "Haight"),
          ("happisle", "Happy Isle"), ("joffburg", "Joffburg"),
          ("kamakura", "Kamakura"), ("kobe", "Kobe"),
          ("kowloon", "Kowloon"), ("kyoto", "Kyoto"),
          ("linecity", "Line City"), ("med_isle", "Medieval Isle"),
          ("ndulls", "New Dulls"), ("neatmap", "Neat Map"),
          ("radial", "Radial"), ("senri", "Senri"),
          ("southpac", "South Pacific"), ("splats", "Splats"),
          ("wetcity", "Wet City"), ("yokohama", "Yokohama"))
CITY_ROWS = 12


def load(s, o, pick=10, page=None, mini=True, error=""):
    """pick: the chosen city, or None with a page."""
    page = pick // CITY_ROWS if page is None else page
    pages = (len(CITIES) + CITY_ROWS - 1) // CITY_ROWS
    s.fill(0, 0, W, H, PANEL)
    s.text(SX0, 14, "Load City", YELLOW)
    s.textr(SX1, 14, "%d of %d" % (page + 1, pages), GREY)
    s.fill(SX0, 26, SX1 - SX0, 1, EDGE)
    for i in range(page * CITY_ROWS, min(len(CITIES), (page + 1) * CITY_ROWS)):
        y = 33 + 13 * (i % CITY_ROWS)
        if i == pick:
            s.fill(SX0, y - 2, 152, 13, SELECT)
        s.text(SX0 + 4, y, CITIES[i][1], WHITE, SX0 + 148)
    if mini:
        draw_mini(s, o, o.city("cities/%s.cty" % CITIES[pick][0]), *MINI, 1)
    s.frame(174, 31, 124 - 2, 104, EDGE)
    s.text(SX0, ERROR_Y, error, RED)
    keys(s, 212, (("A", "Start"), ("B", "Back")))


def briefing(s, o, n=1):
    s.fill(0, 0, W, H, PANEL)
    draw_map(s, o, o.city("res/snro.%d" % (n * 111)), 40 * 16, 40 * 16)
    s.shade()
    notice(s, o, n, SX0, None, SX1 - SX0, (("A", "Start"), ("C", "Back")))


def map_hud(s, o):
    c = o.city("cities/kamakura.cty")
    draw_map(s, o, c, *VIEW)
    cursor(s, 144, 112, 3)
    hud(s, c, o.tools[0][0], o.tools[0][1])


def map_full(s, o):
    draw_map(s, o, o.city("cities/kamakura.cty"), *VIEW)
    cursor(s, 144, 112, 3)


def map_message(s, o):
    c = o.city("cities/kamakura.cty")
    draw_map(s, o, c, *VIEW)
    cursor(s, 144, 112, 3)
    hud(s, c, o.stri(301)[11], "", RED)


ICONS = ("icres iccom icind icfire icqry icpol icwire icdozr icrail icroad "
         "icchlk icersr icstad icpark icseap iccoal icnuc icairp").split()
TOOL_ROWS = ((0, 1, 2, 3, 5, 13), (9, 8, 6, 7, 4, 10, 11),
             (12, 14, 15, 16, 17))


def tool_places(o, pick):
    """Each tool's (tool, x, y, icon), row by row."""
    out, y = [], 14
    for row in TOOL_ROWS:
        imgs = [(t, smooth(o.icon(ICONS[t], t == pick))) for t in row]
        hgt = max(len(i) for _, i in imgs)
        gap = (SX1 - SX0 - sum(len(i[0]) for _, i in imgs)) // len(row)
        x = SX0 + gap // 2
        for t, i in imgs:
            out.append((t, x, y + (hgt - len(i)) // 2, i))
            x += len(i[0]) + gap
        y += hgt + 8
    return out


def tools_over(s, o, pick, price):
    """The tools, over a picture of the map."""
    s.shade()
    s.panel(6, 8, 308, 222)
    places = tool_places(o, pick)
    for _, x, y, i in places:
        s.image(x, y, i)
    # Last, because the icons of a row can touch.
    for t, x, y, i in places:
        if t == pick:
            s.frame(x - 3, y - 3, len(i[0]) + 6, len(i) + 6, YELLOW)
    s.text(SX0, 196, o.tools[pick][0])
    s.textr(SX1, 196, price, YELLOW)
    keys(s, 212, (("A", "Take"), ("B", "Close")))


def tools(s, o):
    draw_map(s, o, o.city("cities/kamakura.cty"), *VIEW)
    tools_over(s, o, 3, o.tools[3][1])


MENU = ("Budget", "Evaluation", "Graph", "Maps", "Disasters", "Options",
        "Speed", "Save City", "Choose City!")
OPTIONS = (("Auto Budget", 0), ("Auto Goto", 1), ("Auto Bulldoze", 1),
           ("Disasters", 1), ("Sound", 1), ("Animation", 1),
           ("Messages", 1), ("Notices", 1))
DISASTERS = ("Monster", "Fire", "Flood", "Meltdown", "Tornado", "Earthquake")
SPEEDS = ("Super Fast", "Fast", "Normal", "Slow", "Super Slow", "Pause")


def menu_over(s, pick, items=(), at=0, lines=MENU, dim=()):
    """The menu's panels. items: what is beside the chosen line, if anything."""
    s.panel(SX0, 24, 116, 14 + 16 * len(lines))
    for i, m in enumerate(lines):
        y = 34 + 16 * i
        if i == pick:
            s.fill(SX0 + 2, y - 4, 112, 16, SELECT)
        s.text(SX0 + 10, y, m, DIM if m in dim else WHITE, SX0 + 112)
    if items:
        y0 = min(24 + 16 * pick, 190 - 16 * len(items))
        y0 = max(y0, 24)
        s.panel(SX0 + 120, y0, 150, 14 + 16 * len(items))
    for i, (t, on, value) in enumerate(items):
        y = y0 + 10 + 16 * i
        if i == at:
            s.fill(SX0 + 122, y - 4, 146, 16, SELECT)
        s.text(SX0 + 130, y, t, DIM if t in dim else WHITE, SX0 + 230)
        if value:
            s.textr(SX0 + 262, y, value, GREEN if on else DIM)
    menu_keys(s)


def menu_keys(s):
    s.fill(0, 206, W, 34, PANEL)
    keys(s, 212, (("A", "Choose"), ("C", "Back"), ("P", "Close")))


def menu_with(s, o, pick, items):
    c = o.city("cities/kamakura.cty")
    draw_map(s, o, c, *VIEW)
    s.shade()
    menu_over(s, pick, items)


def menu(s, o):
    menu_with(s, o, 5, [(t, on, "On" if on else "Off") for t, on in OPTIONS])


def disasters(s, o):
    menu_with(s, o, 4, [(t, 0, "") for t in DISASTERS])


def speed(s, o):
    menu_with(s, o, 6, [(t, t == "Normal", "*" if t == "Normal" else "")
                        for t in SPEEDS])


def question_over(s, o, n, yes=0):
    """What the original asks before the nth of DISASTERS (UIDisaster)."""
    title_, text, answers = o.question
    s.panel(46, 64, 220, 92)
    s.fill(48, 66, 216, 15, RED)
    s.text(56, 69, title_, BLACK, 262)
    s.text(56, 88, text, WHITE, 262)
    s.text(56, 99, o.actions[DISASTERS[n]], WHITE, 262)
    s.fill(48, 116 + 16 * yes, 216, 16, SELECT)
    for i, t in enumerate(answers):
        s.text(56, 120 + 16 * i, t, WHITE, 262)
    menu_keys(s)


def question(s, o):
    draw_map(s, o, o.city("cities/kamakura.cty"), *VIEW)
    s.shade()
    question_over(s, o, 0)


def budget(s, o):
    c = o.city("cities/kamakura.cty")
    s.fill(0, 0, W, H, PANEL)
    s.text(SX0, 14, "Budget", YELLOW)
    s.textr(SX1, 14, "Timeout in 30 seconds ...", GREY)
    s.fill(SX0, 26, SX1 - SX0, 1, EDGE)
    rows = (("Tax Rate", None, c.tax, 20),
            ("Road Fund", (1184, 1184), 100, 100),
            ("Fire Fund", (900, 1000), 90, 100),
            ("Police Fund", (1400, 1400), 100, 100))
    y = 33
    for i, (name, f, pct, top) in enumerate(rows):
        if i == 0:
            s.fill(SX0, y - 3, SX1 - SX0, 25, SELECT)
        s.text(SX0 + 4, y, name)
        if f:
            t = "%d%% of %s = %s" % (pct, dollars(f[1]), dollars(f[0]))
        else:
            t = "%d%%" % pct
        s.textr(SX1 - 4, y, t)
        s.fill(SX0 + 4, y + 12, 272, 6, FIELD)
        s.fill(SX0 + 4, y + 12, 272 * pct // top, 6,
               GREEN if i else YELLOW)
        y += 27
    s.fill(SX0, y, SX1 - SX0, 1, EDGE)
    y += 6
    flow = 5210
    for l, v, col in (("Taxes Collected", dollars(8694), WHITE),
                      ("Cash Flow", "+" + dollars(flow), GREEN),
                      ("Previous Funds", dollars(c.funds), WHITE),
                      ("Current Funds", dollars(c.funds + flow), YELLOW)):
        s.text(SX0 + 4, y, l, GREY)
        s.textr(SX1 - 4, y, v, col)
        y += 12
    keys(s, 198, (("A", "Continue With These Figures"), ("X", "Cancel")))
    keys(s, 212, (("B", "Reset"), ("C", "Enable Auto Budget")))


def evaluation(s, o):
    c = o.city("cities/kamakura.cty")
    s.fill(0, 0, W, H, PANEL)
    s.text(SX0, 14, "City Evaluation  %d" % c.year, YELLOW)
    s.fill(SX0, 26, SX1 - SX0, 1, EDGE)
    s.text(SX0, 32, "Public Opinion", BLUE)
    s.text(SX0, 46, "Is the mayor doing a good job?", GREY)
    for i, (l, v, col) in enumerate((("YES", 64, GREEN), ("NO", 36, RED))):
        y = 59 + 12 * i
        s.text(SX0 + 8, y, l)
        s.fill(SX0 + 40, y + 1, 180, 6, FIELD)
        s.fill(SX0 + 40, y + 1, 180 * v // 100, 6, col)
        s.textr(SX1 - 4, y, "%d%%" % v)
    s.text(SX0, 87, "What are the worst problems?", GREY)
    for i, (l, v) in enumerate((("TRAFFIC", 41), ("HOUSING COSTS", 22),
                                ("CRIME", 13), ("TAXES", 9))):
        s.text(SX0 + 8, 100 + 12 * i, l)
        s.textr(SX1 - 4, 100 + 12 * i, "%d%%" % v)
    s.fill(SX0, 150, SX1 - SX0, 1, EDGE)
    left = (("Population:", "58,340"), ("Net Migration:", "+420"),
            ("Assessed Value:", "$96,180,000"))
    y = 156
    for l, v in left:
        s.text(SX0, y, l, GREY)
        s.textr(SX1 - 4, y, v)
        y += 11
    s.text(SX0, y, "Category:", GREY)
    s.text(SX0 + 66, y, "CAPITAL")
    s.text(168, y, "Game Level:", GREY)
    s.textr(SX1 - 4, y, "Easy")
    y += 13
    s.text(SX0, y, "Current Score:", GREY)
    s.text(SX0 + 98, y, "612", YELLOW)
    s.text(168, y, "Annual Change:", GREY)
    s.textr(SX1 - 4, y, "14", GREEN)
    keys(s, 214, (("A", "Close"),))


HIST = (("Residential", GREEN), ("Commercial", BLUE), ("Industrial", YELLOW),
        ("Crime", RED), ("Pollution", rgb("c89058")), ("Cash Flow", WHITE))


def graphs(s, o):
    c = o.city("cities/kamakura.cty")
    s.fill(0, 0, W, H, PANEL)
    s.text(SX0, 14, "Graph", YELLOW)
    s.textr(SX1, 14, "120 Years", WHITE)
    s.textr(SX1 - 70, 14, "10 Years", DIM)
    s.fill(SX0, 26, SX1 - SX0, 1, EDGE)
    x0, y0, gh = SX0 + 4, 34, 128
    s.fill(x0 - 2, y0 - 2, 244, gh + 4, FIELD)
    for k in range(1, 4):
        s.fill(x0, y0 + gh * k // 4, 240, 1, rgb("283048"))
    for k in range(1, 12):
        s.fill(x0 + 20 * k, y0, 1, gh, rgb("283048"))
    # drawMonth and doAllGraphs (w_graph.c): R, C and I share one scale
    # when the largest is over 128, newest value on the right.
    top = max(max(c.hist[k][120:]) for k in range(3))
    scale = 128.0 / top if top > 128 else 1.0
    for k, (name, col) in enumerate(HIST):
        prev = None
        for i in range(120):
            v = c.hist[k][120 + i]
            v = int(v * (scale if k < 3 else 1.0))
            v = max(0, min(255, v))
            y = y0 + gh - 1 - v * (gh - 1) // 255
            x = x0 + 2 * (119 - i)
            a, b = (y, y) if prev is None else (min(y, prev), max(y, prev))
            s.fill(x, a, 2, max(2, b - a + 1), col)
            prev = y
        ix, iy = SX0 + 4 + (k % 3) * 94, 172 + (k // 3) * 16
        s.fill(ix, iy, 8, 8, col)
        s.text(ix + 12, iy, name)
    keys(s, 212, (("L", ""), ("R", "Years"), ("A", "Show/hide"),
                 ("C", "Close")))


def disaster_notice(s, o):
    draw_map(s, o, o.city("cities/kamakura.cty"), *VIEW)
    s.shade()
    notice(s, o, 43, SX0, None, SX1 - SX0, (("A", "Close"), ("C", "Go there")))


def win_over(s, o):
    # The picture's own background is the original window's grey.
    back = rgb("b0b0b0")
    key = [[None if p == back else p for p in row]
           for row in o.icon("key2city")]
    s.panel(SX0 + 60, 14, 168, 64)
    s.image(SX0 + 77, 18, key)
    notice(s, o, 100, SX0, 84, SX1 - SX0, (("A", "Close"),))


def win(s, o):
    draw_map(s, o, o.city("cities/kamakura.cty"), *VIEW)
    s.shade()
    win_over(s, o)


def lose_over(s, o):
    """The original's answer to it is "Ok"."""
    notice(s, o, 200, SX0, None, SX1 - SX0, (("A", "Ok"),))


def lose(s, o):
    draw_map(s, o, o.city("cities/kamakura.cty"), *VIEW)
    s.shade()
    lose_over(s, o)


QX = 108                        # left edge of the query box


def query(s, o):
    c = o.city("cities/kamakura.cty")
    draw_map(s, o, c, *VIEW)
    cursor(s, 64, 112, 1)
    colour, title_, _, body = o.messages[9]
    labels = re.findall(r"(\w+:)", body)
    s.panel(QX, 56, SX1 - QX, 108)
    s.fill(QX + 2, 58, SX1 - QX - 4, 15, colour)
    s.text(QX + 8, 61, title_, BLACK)
    st, zone = o.stri(202), o.stri(219)
    for i, (l, v) in enumerate(zip(labels, (zone[10], st[1], st[6], st[9],
                                            st[13], st[17]))):
        s.text(QX + 8, 80 + 13 * i, l, GREY)
        s.text(QX + 70, 80 + 13 * i, v, WHITE, SX1 - 4)
    hud(s, c, o.tools[4][0], o.tools[4][1])


def save(s, o):
    s.fill(0, 0, W, H, PANEL)
    s.text(SX0, 14, "Save City", YELLOW)
    s.fill(SX0, 26, SX1 - SX0, 1, EDGE)
    s.text(SX0, 33, "Kamakura, Jan 1993", WHITE)
    s.text(SX0, 46, "This save needs", GREY)
    s.textr(SX1, 46, "7,904 bytes")
    s.text(SX0, 58, "Free space", GREY)
    s.textr(SX1, 58, "5,120 bytes", RED)
    s.fill(SX0, 72, SX1 - SX0, 1, EDGE)
    s.text(SX0, 78, "Saved cities", BLUE)
    for i, (n, d, b) in enumerate((("Kamakura", "Mar 1988", "7,812"),
                                   ("Dullsville", "Jul 1921", "5,460"),
                                   ("New Town", "Nov 1904", "3,228"))):
        y = 94 + 16 * i
        if i == 1:
            s.fill(SX0, y - 4, SX1 - SX0, 16, SELECT)
        s.text(SX0 + 4, y, n)
        s.text(SX0 + 110, y, d, GREY)
        s.textr(SX1 - 4, y, b + " bytes", WHITE)
    y = 150
    for l in font.wrap("Not enough space. Delete an older Micropolis save, "
                       "or save over one.", SX1 - SX0):
        s.text(SX0, y, l, YELLOW)
        y += 12
    keys(s, 198, (("A", "Save over"), ("X", "Delete")))
    keys(s, 212, (("C", "Back"),))


# The original's colours (w_x.c), and its keys to them: legendmm.xpm and
# legendpm.xpm. The power map has none there.
VALUES = tuple(rgb(c) for c in ("ff0000", "ff7f00", "ffff00", "bfbfbf"))
CHANGES = tuple(rgb(c) for c in ("00e600", "007f00", "ff7f00", "ffff00"))
GRID = tuple(rgb(c) for c in ("ff0000", "6666e6", "bfbfbf"))
PLAIN_KEY, VALUE_KEY, CHANGE_KEY, POWER_KEY = range(4)
MAP_KEYS = (PLAIN_KEY,) * 4 + (POWER_KEY, PLAIN_KEY, VALUE_KEY, CHANGE_KEY) + \
    (VALUE_KEY,) * 6            # for each of the 14 maps
MAP_X, MAP_Y = 16, 24           # the city map's picture, at 2 pixels a tile


def map_side(s, key):
    """Beside the city map: the buttons, and what the colours mean."""
    keys(s, 26, (("L", ""),), 264)
    keys(s, 26, (("R", ""),), 282)
    s.text(264, 40, "Next", GREY)
    keys(s, 64, (("A", ""),), 264)
    s.text(264, 78, "Go", GREY)
    keys(s, 102, (("C", ""),), 264)
    s.text(264, 116, "Close", GREY)
    if key == POWER_KEY:
        for i, (c, what) in enumerate(zip(GRID, ("On", "Off", "Wire"))):
            s.fill(264, 146 + 26 * i, 31, 10, c)
            s.text(264, 158 + 26 * i, what, GREY)
    elif key != PLAIN_KEY:
        top, colours, bottom = (("Max", VALUES, "Min") if key == VALUE_KEY
                                else ("More", CHANGES, "Less"))
        s.text(264, 146, top, GREY)
        for i, c in enumerate(colours):
            s.fill(264, 158 + 13 * i, 31, 12, c)
        s.text(264, 212, bottom, GREY)


def map_title(s, o, kind):
    s.text(MAP_X, 12, o.maptitles[kind], YELLOW)


def overlay_map(s, o):
    c = o.city("cities/kamakura.cty")
    s.fill(0, 0, W, H, PANEL)
    draw_mini(s, o, c, MAP_X, MAP_Y, 2)
    s.frame(MAP_X - 2, MAP_Y - 2, 244, 204, EDGE)
    x, y = MAP_X + VIEW[0] // 8, MAP_Y + VIEW[1] // 8
    s.frame(x - 1, y - 1, 42, 32, YELLOW, 1)
    map_title(s, o, 0)
    map_side(s, MAP_KEYS[0])


SCREENS = (("00-title", title), ("01-start", start),
           ("02-briefing", briefing),
           ("03-map", map_hud),
           ("04-map-no-hud", map_full),
           ("05-map-message", map_message), ("06-tools", tools),
           ("07-menu-options", menu), ("08-menu-disasters", disasters),
           ("09-menu-speed", speed), ("10-budget", budget),
           ("11-evaluation", evaluation), ("12-graphs", graphs),
           ("13-notice", disaster_notice), ("14-win", win),
           ("15-query", query), ("16-save", save),
           ("17-city-map", overlay_map), ("18-load", load),
           ("19-disaster-question", question), ("20-lose", lose))


# ---- every original string ----

def fit(o):
    """Lays out every original string where its screen puts it."""
    bad = 0
    n = 0

    def try_(what, f):
        nonlocal bad, n
        n += 1
        try:
            f()
        except (ValueError, KeyError) as e:
            bad += 1
            print("does not fit: %s: %s" % (what, e))

    for num in sorted(o.messages):
        try_("notice %d" % num, lambda: notice(
            Screen(), o, num, SX0, 84 if num == 100 else None, SX1 - SX0,
            (("A", "Close"), ("C", "Go there"))))
    for t in o.stri(301):
        if t:
            try_("message", lambda: Screen().text(SX0, 214, t))
    for t in o.stri(202):
        if t:
            try_("query value", lambda: Screen().text(
                QX + 70, 80, t, 0, SX1 - 4))
    for t in o.stri(219):
        if t:
            try_("query zone", lambda: Screen().text(
                QX + 70, 80, t, 0, SX1 - 4))
    for name, cost in o.tools:
        try_("tool", lambda: Screen().text(
            SX0, 196, name, 0, SX1 - font.width(cost) - 8))
    for t in o.stri(356):
        if t:
            try_("tool string", lambda: Screen().text(SX0, 196, t))
    for i, t in enumerate(DISASTERS):
        try_("question " + t, lambda: question_over(Screen(), o, i))
    for t in o.maptitles:
        try_("map title", lambda: Screen().text(SX0, 12, t))
    print("%d original strings tried, %d do not fit" % (n, bad))
    return bad


def write(path, px):
    raw = b"".join(b"\0" + bytes((v << 3 | v >> 2)
                                 for p in r
                                 for v in (p >> 10 & 31, p >> 5 & 31, p & 31))
                   for r in px)

    def chunk(k, d):
        return (struct.pack(">I", len(d)) + k + d
                + struct.pack(">I", zlib.crc32(k + d) & 0xffffffff))
    with open(path + ".png", "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n"
                + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))
    with open(path + ".rgb555", "wb") as f:
        for r in px:
            f.write(struct.pack(">%dH" % W, *r))


def main():
    if len(sys.argv) not in (3, 4):
        sys.exit(__doc__)
    o = Original(sys.argv[1])
    if len(sys.argv) == 3:
        os.makedirs(sys.argv[2], exist_ok=True)
        for name, f in SCREENS:
            s = Screen()
            f(s, o)
            write(os.path.join(sys.argv[2], name), s.px)
        print("%d screens in %s" % (len(SCREENS), sys.argv[2]))
    sys.exit(1 if fit(o) else 0)


if __name__ == "__main__":
    main()
