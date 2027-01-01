#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The controller against the original's mouse (PORT_PLAN, M5's gate).

Each test script that uses a tool has mouse presses, drags and releases. Here each becomes the button presses that do the same with
the cursor: the D-pad to the tile, A down, the D-pad along every tile that the
drag crosses, A up. The tiles come from the original's ToolDrag, written again
here. The presses run through the game's own input code and city (inputtest.c),
and every line must be the golden trace's: the state, and every call so far, so
the same tool calls in the same order.

Two scripts draw with chalk at single pixels, where the cursor can't go. Those
points are moved to the middle of their tiles, and the original (refsim) runs
that.

Then random presses, as a player might make them, with drags in every
direction and over the map's edges. What they ask for is written as a script
of mouse events, and the original must end the same.

Run from the root of the tree, after building build/play/inputtest and refsim.
Usage: inputcheck.py [RANDOM RUNS]
"""
import concurrent.futures
import glob
import os
import random
import re
import struct
import subprocess
import sys

REF = "ref/micropolis-activity"
OUT = "build/play/input"
REFSIM = ["build/ref-gcc-O0/refsim", "-H", REF, "-T",
          "ref/patches/headless/headless.tcl"]
TOOLS = ("res com ind fire query police wire dozer rail road chalk eraser "
         "stadium park seaport coal nuclear airport").split()
OPTIONS = ("autobudget autogoto autobulldoze disasters sound animation "
           "messages notices").split()
LEFT, RIGHT, UP, DOWN, USE = 1, 2, 4, 8, 16
BUTTONS, TAKE, ASK = 0, 1, 2
PLACE, PRIORITY, PAUSE, DISASTER = 1, 2, 3, 4
OPTION, PAN, BUDGET, TAX, SPEED = 9, 10, 11, 12, 13
DISASTERS = "monster fire flood meltdown tornado earthquake".split()
W, H = 120, 100
START = (W // 2, H // 2)


def places():
    text = open("platform/play/live.c").read()
    body = text[text.index("live_places[] = {"):]
    body = body[:body.index("};")]
    found = re.findall(r'\{ "[^"]*", (?:"([^"]*)"|NULL), (\d)', body)
    return [f or int(n) for f, n in found]


def place_of(start):
    """A start's index into them, and its level, from 0."""
    kind, arg = start
    return places().index({"generate": 0, "city": arg}.get(kind) if
                          kind != "scenario" else int(arg)), \
        int(arg) - 1 if kind == "generate" else 0


def f32(v):
    return struct.unpack("f", struct.pack("f", v))[0]


def crossed(a, b):
    """The tiles ToolDrag gives to a tool of one tile, dragged from a to b
    (w_tool.c, 1605-1664)."""
    (x0, y0), (x1, y1) = a, b
    dx, dy = x1 - x0, y1 - y0
    if dx == dy == 0:
        return []
    out, (lx, ly) = [], a
    step = f32(.3 / max(abs(dx), abs(dy)))
    rx, ry = float(dx < 0), float(dy < 0)
    i = 0.0
    while i <= f32(1 + step):
        tx, ty = f32(x0 + f32(i * dx)), f32(y0 + f32(i * dy))
        dtx, dty = abs(f32(tx - lx)), abs(f32(ty - ly))
        if dtx >= 1 or dty >= 1:
            if dtx >= 1 and dty >= 1:
                out.append((int(f32(tx + rx)), ly) if dtx > dty else
                           (lx, int(f32(ty + ry))))
            lx, ly = int(f32(tx + rx)), int(f32(ty + ry))
            out.append((lx, ly))
        i = f32(i + step)
    return out


class Presses:
    """Writes a replay (replay.h)."""

    def __init__(self, level, options, priority=2, speed=3):
        self.lines = ["%d %d %d %s" % (level, priority, speed,
                                       " ".join(map(str, options)))]
        self.at = START
        self.use = 0

    def add(self, frame, kind, a=0, b=0):
        self.lines.append("%d %d %d %d" % (frame, kind, a, b))

    def to(self, frame, x, y):
        """The D-pad, a press for each tile, both ways at once if need be."""
        while self.at != (x, y):
            dx = (x > self.at[0]) - (x < self.at[0])
            dy = (y > self.at[1]) - (y < self.at[1])
            way = {-1: LEFT, 1: RIGHT, 0: 0}[dx] | {-1: UP, 1: DOWN, 0: 0}[dy]
            self.add(frame, BUTTONS, way | self.use)
            self.add(frame, BUTTONS, self.use)
            self.at = (self.at[0] + dx, self.at[1] + dy)

    def button(self, frame, use):
        self.use = USE if use else 0
        self.add(frame, BUTTONS, self.use)

    def write(self, path):
        open(path, "w").write("\n".join(self.lines) + "\n")


def parse(path):
    head, events = {"option": {}}, []
    for line in open(path):
        words = line.split("#")[0].split()
        if not words:
            continue
        if words[0][0] == "@":
            events.append((int(words[0][1:]), words[1], words[2:]))
        elif words[0] == "option":
            head["option"][words[1]] = int(words[2])
        else:
            head[words[0]] = words[1:]
    return head, events


def presses_for(head, events):
    p = Presses(place_of(head["start"])[1], [head["option"][o] for o in OPTIONS],
                int(head["priority"][0]), int(head["speed"][0]))
    tool = "dozer"
    way, start = None, None     # a constrained drag's: "x", "y" or not yet
    for frame, what, args in events:
        if what == "tool":
            tool = args[0]
            p.add(frame, TAKE, TOOLS.index(tool))
        elif what == "option":
            p.add(frame, ASK, OPTION,
                  2 * OPTIONS.index(args[0]) + int(args[1]))
        elif what == "start":
            place, level = place_of(args)
            p.add(frame, ASK, PLACE, place + 256 * level)
            p.at, tool = START, "dozer"
        elif what == "disaster":
            p.add(frame, ASK, DISASTER, DISASTERS.index(args[0]))
        elif what in ("pause", "resume"):
            p.add(frame, ASK, PAUSE, int(what == "pause"))
        elif what in ("priority", "speed", "tax"):
            p.add(frame, ASK, {"priority": PRIORITY, "speed": SPEED,
                               "tax": TAX}[what], int(args[0]))
        elif what == "budget" and args[0] == "open":
            p.add(frame, ASK, BUDGET)
        elif what == "budget" and args[0] == "continue":
            pass                 # live.c answers at once
        elif what == "pan":
            p.add(frame, ASK, PAN, int(args[0]) // 16 * H + int(args[1]) // 16)
        elif what in ("down", "cdown", "drag", "up"):
            px, py = int(args[0]), int(args[1])
            x, y = px // 16, py // 16
            if tool == "chalk":  # by_tile's
                x, y = (px - 5) // 16, (py + 11) // 16
            if what in ("down", "cdown"):
                p.to(frame, x, y)
                p.button(frame, 1)
                way, start = what == "cdown" and "?", (px, py)
                continue
            # game.c's track_drag: more than a tile one way chooses it.
            if way == "?":
                if abs(px - start[0]) > 16:
                    way = "x"
                elif abs(py - start[1]) > 16:
                    way = "y"
            if way in ("x", "?"):
                y = start[1] // 16
            if way in ("y", "?"):
                x = start[0] // 16
            # Chalk and eraser only get the points themselves.
            for tile in ([(x, y)] if tool in ("chalk", "eraser") else
                         crossed(p.at, (x, y))):
                p.to(frame, *tile)
            if what == "up":
                p.button(frame, 0)
        else:
            sys.exit("inputcheck: no presses for %s" % what)
    return p


def point(tool, x, y):
    """Where the mouse points for a tile: at its middle. The chalk writes 5
    pixels left of the pointer and 11 under it (w_tool.c, do_tool), so its tip
    is put there, but for the first row, which the tip can't reach."""
    if tool == "chalk":
        return x * 16 + 13, max(y * 16 - 3, 0)
    return x * 16 + 8, y * 16 + 8


def frames_of(text):
    return [line for line in text.splitlines() if line.startswith("F ")]


def run(cmd):
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    text = r.stdout.decode("latin-1")
    if r.returncode:
        sys.exit("inputcheck: %s: %s" % (" ".join(cmd), text[-500:]))
    return text


def play(name, head, presses):
    path = "%s/%s.txt" % (OUT, name)
    presses.write(path)
    # Some of the random runs have room for 4 strokes of chalk only.
    few = "-few" if re.match(r"random-\d*[37]$", name) else ""
    return run(["build/play/inputtest" + few, str(place_of(head["start"])[0]),
                head["seed"][0], head["frames"][0], head["every"][0], path])


def same(name, got, want):
    if not want or got == want:
        return None if want else "FAILED %s: no frames to compare" % name
    for g, w in zip(got, want):
        if g != w:
            return "FAILED %s: %s, not %s" % (name, g, w)
    return "FAILED %s: %d lines, not %d" % (name, len(got), len(want))


def by_tile(text, name):
    """The script with its chalk and its eraser on whole tiles, and
    stopping at each on the way, as the cursor does."""
    out, at, tool = [], None, None
    for line in text.splitlines():
        line = re.sub("^name .*", "name " + name, line)
        m = re.match(r"@\d+ tool (\w+)", line)
        tool = m.group(1) if m else tool
        m = re.match(r"(@\d+) (down|drag|up) (\d+) (\d+)", line)
        if not m or tool not in ("chalk", "eraser"):
            out.append(line)
            continue
        to = int(m.group(3)) // 16, int(m.group(4)) // 16
        at = to if m.group(2) == "down" else at
        while at != to:
            at = tuple(a + (b > a) - (b < a) for a, b in zip(at, to))
            out.append("%s drag %d %d" % ((m.group(1),) + point(tool, *at)))
        if m.group(2) != "drag":
            out.append("%s %s %d %d" % (m.groups()[:2] + point(tool, *at)))
    return "\n".join(out) + "\n"


def scripts():
    """Every script that presses a tool's button or starts another game. Not
    one that asks for a city's file that isn't there: the game finds that out
    before it asks the core (docs/STUB_SPEC.md, section 5). Nor one that starts
    a game and does more on the budget screen than close it: the game closes it
    itself until M7 builds it."""
    found, starts = [], 0
    for p in sorted(glob.glob("tests/scripts/*/*.mps")):
        text = open(p).read()
        started = re.findall(r"^@\d+ start (\w+) (\S+)", text, re.M)
        if any(k == "city" and c not in places() for k, c in started):
            continue
        if started and (not re.search(r"^answer budget continue", text, re.M) or
                        re.search(r"^@\d+ (fund|budget cancel)", text, re.M)):
            continue
        if started or re.search(r"^@\d+ c?down ", text, re.M):
            found.append(p)
            starts += bool(started)
    if len(found) < 15 or starts < 2:
        sys.exit("inputcheck: only %d scripts use a tool or start a game, "
                 "%d of them a game" % (len(found), starts))
    return found


def chalk(path):
    return re.search(r"^@\d+ tool chalk", open(path).read(), re.M)


def as_presses(path):
    """((the script's header, its presses), the frames to be equal to)."""
    name = os.path.basename(path)[:-4]
    if chalk(path):
        name += "-tiles"
        text = by_tile(open(path).read(), name)
        os.makedirs(OUT, exist_ok=True)
        path = "%s/%s.mps" % (OUT, name)
        open(path, "w").write(text)
        want = frames_of(run(REFSIM + ["-r", path]))
    else:
        golden = path.replace("/scripts/", "/golden/")[:-4] + ".result"
        # A new script has none yet (tests/scripts/PENDING).
        want = frames_of(open(golden).read() if os.path.exists(golden) else
                         run(REFSIM + ["-r", path]))
    head, events = parse(path)
    return (head, presses_for(head, events)), want


def script(path):
    name = os.path.basename(path)[:-4]
    (head, presses), want = as_presses(path)
    text = play(name, head, presses)
    asked = sum(line.startswith("R ") for line in text.splitlines())
    return same(name, frames_of(text), want) or \
        "%s: %d requests, %d lines equal to %s" % (
            name, asked, len(want),
            "the original with its points on whole tiles" if chalk(path) else
            "its golden trace" if os.path.exists(path.replace(
                "/scripts/", "/golden/")[:-4] + ".result") else
            "the original")


def mouse(text):
    """The requests (R lines) as a script's events. The reference's window is
    smaller than the map, so each point is panned to first. A batch has one
    update of the screen, however many ask for it, so that changes nothing."""
    out, tool = [], "dozer"
    for line in text.splitlines():
        if line[:2] != "R ":
            continue
        frame, kind, arg = (int(v) for v in line[2:].split())
        if kind == 5:
            tool = TOOLS[arg]
            out.append("@%d tool %s" % (frame, tool))
        else:
            x, y = arg // H, arg % H
            out.append("@%d pan %d %d" % (frame, x * 16 + 8, y * 16 + 8))
            out.append("@%d %s %d %d" % (
                (frame, {6: "down", 7: "drag", 8: "up"}[kind])
                + point(tool, x, y)))
    return out


def anything(n):
    """Random presses, against the original's mouse."""
    rnd, name = random.Random(n), "random-%d" % n
    places_ = [["generate", "1"], ["generate", "3"], ["city", "haight.cty"],
               ["city", "deadwood.cty"]]
    options = [1, 0, rnd.randrange(2), 0, 0, 1, 1, 1]
    head = {"start": rnd.choice(places_), "seed": [str(n + 1)],
            "frames": ["400"], "every": ["1"]}
    level = int(head["start"][1]) - 1 if head["start"][0] == "generate" else 0
    p = Presses(level, options)
    frame, use, way = 1, 0, 0
    # Half of them begin by the map's edge.
    if n % 2:
        for _ in range(rnd.randrange(50, 130)):
            p.add(frame, BUTTONS, rnd.choice((LEFT, RIGHT)) if n % 4 == 1
                  else LEFT | UP)
            p.add(frame, BUTTONS, 0)
    while frame < 380:
        # As buttons are, held for a while: so with repeats.
        if rnd.random() < .1:
            p.add(frame, BUTTONS, use | way | rnd.choice((32, 64)))
        elif rnd.random() < .03:
            p.add(frame, TAKE, rnd.randrange(18))
        if rnd.random() < .12:
            use = USE - use
        if rnd.random() < .15:
            way = rnd.choice((0, LEFT, RIGHT, UP, DOWN, LEFT | UP, LEFT | DOWN,
                              RIGHT | UP, RIGHT | DOWN, LEFT | RIGHT))
        p.add(frame, BUTTONS, use | way)
        frame += rnd.randrange(2)
    text = play(name, head, p)
    lines = ["micropolis-script 1", "name " + name,
             "start " + " ".join(head["start"]), "seed " + head["seed"][0],
             "frames 400", "every 1", "priority 2", "speed 3"]
    lines += ["option %s %d" % o for o in zip(OPTIONS, options)]
    lines += ["answer budget continue"] + mouse(text)
    path = "%s/%s.mps" % (OUT, name)
    open(path, "w").write("\n".join(lines) + "\n")
    drags = sum(" drag " in line for line in lines)
    error = same(name, frames_of(text), frames_of(run(REFSIM + ["-r", path])))
    return error or drags


def main():
    runs = int(sys.argv[1]) if len(sys.argv) > 1 else 200
    os.makedirs(OUT, exist_ok=True)
    failed = drags = 0
    with concurrent.futures.ThreadPoolExecutor(
            min(12, os.cpu_count() or 4)) as pool:
        for text in pool.map(script, scripts()):
            print(text, flush=True)
            failed += text.startswith("FAILED")
        for got in pool.map(anything, range(runs)):
            if isinstance(got, str):
                print(got, flush=True)
                failed += 1
            else:
                drags += got
    if not failed and runs and drags < 10 * runs:
        sys.exit("inputcheck: random presses made only %d drags" % drags)
    print("input: %s" % ("%d FAILED" % failed if failed else
                         "OK, and %d random runs, %d steps of a drag, equal to "
                         "the original's mouse" % (runs, drags)))
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
