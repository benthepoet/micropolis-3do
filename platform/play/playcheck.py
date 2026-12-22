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

The earthquake's shake is random steps that the original keeps nowhere, so
the picture takes them from the 3DO's log. The state hash covers the random
numbers they came from.

Last, the disc as the player has it: the menu loads Tokyo and sends the
monster, and the game keeps the original's pace.

Run from the root of the tree. Usage: playcheck.py OPERA_CORE
"""
import concurrent.futures
import os
import re
import shutil
import struct
import subprocess
import sys

sys.path.insert(0, "tools/m1")
import render  # noqa: E402

REF = "ref/micropolis-activity"
OUT = "build/play"
WORK = OUT + "/check"
REFSIM = ["build/ref-gcc-O0/refsim", "-H", REF, "-T",
          "ref/patches/headless/headless.tcl"]
DISASTERS = ["monster", "tornado", "earthquake", "fire", "flood", "meltdown"]
WORLD_Y = 100

# name, place, seed, frame, tick, (disaster, at frame), view. The view is a
# position, or a sprite type to put in the middle.
CASES = [
    ("deadwood", "deadwood.cty", 1, 640, 3, None, (1552, 992)),
    ("deadwood-copter", "deadwood.cty", 1, 1000, 6, None, 2),
    ("kobe-corner", "kobe.cty", 7, 333, 0, None, (-16, -16)),
    ("yokohama-train", "yokohama.cty", 5, 900, 1, None, 1),
    ("tokyo-monster", 5, 3, 200, 2, ("monster", 100), 5),
    # All four factories with power, and three of them without (FACTORIES).
    ("kobe-factories", "kobe.cty", 7, 333, 6, None, (0, 1056)),
    ("tokyo-factories", 5, 3, 200, 3, ("monster", 100), (768, 736)),
    ("tokyo-ship", 5, 3, 200, 0, ("monster", 100), 4),
    ("tokyo-plane", 5, 3, 150, 6, ("monster", 100), 3),
    ("bern-tornado", 4, 4, 200, 7, ("tornado", 100), 6),
    ("boston-quake", 7, 6, 130, 4, ("earthquake", 100), (800, 680)),
    ("hamburg-bombs", 3, 8, 90, 1, None, 7),
    # Without power, and the bolts showing: flagBlink is -1 at both frames.
    ("hamburg-dark", 3, 8, 300, 5, None, (400, 320)),
    ("tokyo-dark", 5, 3, 250, 3, ("monster", 100), (640, 640)),
    ("wetcity-edge", "wetcity.cty", 9, 500, 5, None, (1616, 1376)),
]

# Centre tiles, and whether each has power, that must be in the picture.
FACTORIES = {
    "kobe-factories": {(643, 1), (652, 1), (679, 1), (688, 1)},
    "tokyo-factories": {(643, 0), (652, 0), (688, 0), (643, 1), (688, 1)},
}


def places():
    text = open("platform/play/live.c").read()
    body = text[text.index("live_places[] = {"):]
    body = body[:body.index("};")]
    found = re.findall(r'\{ "[^"]*", (?:"([^"]*)"|NULL), (\d)', body)
    return [f or int(n) for f, n in found]


def run(cmd, **kw):
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                       **kw)
    return r.returncode, r.stdout.decode("latin-1")


# ---- the original ---------------------------------------------------------

def original(name, place, seed, frame, disaster):
    """Runs refsim to the frame. Returns (state, calls, dump)."""
    start = ("city " + place) if isinstance(place, str) else (
        "scenario %d" % place)
    lines = ["micropolis-script 1", "name " + name, "start " + start,
             "seed %d" % seed, "frames %d" % (frame + 1), "every 1",
             "priority 2", "speed 3"]
    # live.c's settings.
    lines += ["option %s %d" % (o, v) for o, v in (
        ("autobudget", 1), ("autogoto", 0), ("autobulldoze", 1),
        ("disasters", 1), ("sound", 1), ("animation", 1), ("messages", 1),
        ("notices", 1))]
    lines.append("answer budget cancel")
    if disaster:
        lines.append("@%d disaster %s" % (disaster[1], disaster[0]))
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


def picture(d, tick, sx, sy, path, with_sprites=True):
    values = displayed(d, tick)
    city = path + ".cty"
    open(city, "wb").write(bytes(3120) + struct.pack(">12000H", *values))
    rows = render.render(OUT + "/gen", city, sx, sy)
    if with_sprites:
        open(path + ".sprites", "w").write(
            "".join("%d %d %d %d\n" % s for s in sprites(d)))
        render.draw_sprites(rows, OUT + "/gen", path + ".sprites", sx, sy)
    render.write_png(path + ".png", rows)
    return b"".join(struct.pack(">320H", *r) for r in rows)


# ---- the 3DO ----------------------------------------------------------------

def disc(name, line):
    """The player's disc, with check.txt added if there is a line."""
    d, iso = "%s/%s.disc" % (WORK, name), "%s/%s.iso" % (WORK, name)
    shutil.copytree(OUT + "/disc", d)
    if line:
        open(d + "/check.txt", "w").write(line + "\n")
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


def png(path):
    data = open(path, "rb").read()
    v = struct.unpack(">%dH" % (len(data) // 2), data)
    render.write_png(path[:-7] + ".png",
                     [v[i:i + 320] for i in range(0, len(v), 320)])


def clamp(v, low, high):
    return min(max(v, low), high)


def case(c):
    """Returns the text to print, starting with "FAILED" if it did."""
    name, place, seed, frame, tick, disaster, view = c
    state, calls, d = original(name, place, seed, frame, disaster)
    shown = sprites(d)
    if isinstance(view, int):
        at = [s for s in shown if s[0] == view]
        if not at:
            return "FAILED %s: no sprite of type %d (%s)" % (name, view, shown)
        view = (clamp(at[0][2] - 136, -16, 1616), clamp(at[0][3] - 96, -16, 1376))
    sx, sy = view
    line = " ".join(str(v) for v in (
        places().index(place), seed, frame, sx + 16, sy + 16, tick,
        DISASTERS.index(disaster[0]) + 1 if disaster else 0,
        disaster[1] if disaster else 0))
    shot = "%s/%s.3do.rgb555" % (WORK, name)
    code, text, said = opera(name, disc(name, line), [
        "--frames", "20000", "--until", "play: held", "--tail", "4",
        "--last-shot", shot])
    if code:
        return "FAILED %s: oprun %d: %s %s" % (name, code, text, said[-300:])
    png(shot)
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
    vx, vy = clamp(sx - dx, -16, 1616), clamp(sy - dy, -16, 1376)
    pc = picture(d, tick, vx, vy, "%s/%s.pc" % (WORK, name))
    data = open(shot, "rb").read()
    wrong = sum(data[i:i + 2] != pc[i:i + 2] for i in range(0, len(pc), 2))
    if wrong or len(data) != len(pc):
        return "FAILED %s: %d pixels differ (%s/%s.*.png)" % (
            name, wrong, WORK, name)
    # What each case is for must be in its picture.
    if isinstance(c[6], int) and pc == picture(
            d, tick, vx, vy, "%s/%s.none" % (WORK, name), False):
        return "FAILED %s: the sprite isn't in the picture" % name
    if name in FACTORIES:
        seen = set()
        for x in range(vx // 16 + 1, (vx + 320) // 16 - 1):
            for y in range(vy // 16 + 1, (vy + 240) // 16 - 1):
                v = d["Map[%d][%d]" % (x, y)] & 0xffff
                seen.add((v & 1023, v >> 15))
        if not FACTORIES[name] <= seen:
            return "FAILED %s: not every factory is in the picture" % name
    if name.endswith("-dark") and (d["flagBlink"] > 0 or 827 not in [
            t for i, t in enumerate(displayed(d, tick))
            if vx <= i // 100 * 16 < vx + 304 and vy <= i % 100 * 16 < vy + 224]):
        return "FAILED %s: no lightning bolt in the picture" % name
    return "%s, frame %d: state %s, calls %s, picture the same (%d sprites, " \
        "shake %d %d)" % (name, frame, state, calls, len(shown), dx, dy)


def played(_):
    """The player's own disc: the menu, a scenario, a monster, the pace."""
    # Tokyo is the 11th place: Left 4 times from Deadwood.
    # First the view: Left for 2 seconds moves it 480 pixels, 4 a blank.
    presses = ["--press", "2200:120:left", "--press", "2400:4:p"]
    t = 2430
    for _ in range(places()[::-1].index(5) + 1):
        presses += ["--press", "%d:4:left" % t]
        t += 20
    presses += ["--shot", "%d:%s/menu.rgb555" % (t + 20, WORK),
                "--press", "%d:4:a" % (t + 40)]
    t += 400
    for button in ("p", "down", "down", "a"):     # the monster is first
        presses += ["--press", "%d:4:%s" % (t, button)]
        t += 30
    presses += ["--shot", "%d:%s/tokyo.rgb555" % (t + 600, WORK)]
    code, text, said = opera("played", disc("played", None),
                             presses + ["--frames", str(t + 610)])
    if code:
        return "FAILED played: oprun %d: %s" % (code, text)
    for shot in ("menu", "tokyo"):
        png("%s/%s.rgb555" % (WORK, shot))
    asked = re.findall(r"play: request (\d+) (\d+)", said)
    want = [("1", str(places().index(5))), ("4", "0")]
    if asked != want or "fatal" in said:
        return "FAILED played: requests %s, want %s" % (asked, want)
    view = re.search(r"play: view (\d+) (\d+)", said)
    if not view or abs(int(view.group(1)) - (1600 - 480)) > 8:
        return "FAILED played: Left moved the view to %s" % (
            view and view.group(0))
    rates = [(int(a), int(b), int(c)) for a, b, c in re.findall(
        r"frames in us: (\d+), of the clock: (\d+), average (\d+)", said)]
    # Real time never runs behind the clock, but for the 3 frames that may
    # be caught up and a blank.
    fast = [r for r in rates if r[1] - r[0] > 3 * 25000 + 16667]
    if len(rates) < 5 or fast:
        return "FAILED played: pace %s" % rates
    return "played: scrolling at full speed, the menu, Tokyo and the monster; 64 frames in %d to %d " \
        "ms (1,600 of the clock)" % (min(r[0] for r in rates) // 1000,
                                     max(r[0] for r in rates) // 1000)


def everywhere(_):
    """Every place in the menu loads and runs, one after another."""
    presses, t, n = [], 2400, len(places())
    for i in range(n):
        # The menu stays at the place loaded last, on its first line.
        for button in ("p", "right", "a"):
            presses += ["--press", "%d:4:%s" % (t, button)]
            t += 20
        t += 300
    code, text, said = opera("everywhere", disc("everywhere", None),
                             presses + ["--frames", str(t)])
    parts = re.split(r"play: request 1 (\d+)", said)
    asked = [int(v) for v in parts[1::2]]
    want = [(i + 1) % n for i in range(n)]
    if code or asked != want or "fatal" in said or not all(
            "frames in us" in p for p in parts[2::2]):
        return "FAILED everywhere: oprun %d, places %s, want %s: %s" % (
            code, asked, want, said[-300:])
    return "everywhere: %d places, one after another" % n


def main():
    global CORE
    CORE = sys.argv[1]
    only = sys.argv[2:]
    shutil.rmtree(WORK, ignore_errors=True)
    os.makedirs(WORK)
    failed = 0
    jobs = [(case, c) for c in CASES if not only or c[0] in only]
    if not only or "played" in only:
        jobs.append((played, None))
    if not only or "everywhere" in only:
        jobs.append((everywhere, None))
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
