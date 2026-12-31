#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The port against the reference on random test scripts.

    random_scripts.py [FIRST [COUNT]]

Makes COUNT scripts (docs/SCRIPT_FORMAT.md) from the numbers FIRST,
FIRST + 1, ..., runs each on refsim and on portsim, and compares the
result files, all but the line that names the runner. One number always
makes the same script. The golden traces are the gate; this covers what
their scripts do not. A script that breaks one of the format's rules as it
runs, such as a tool used while the budget is open, stops both runners,
and they must stop at the same frame with the same words.

Exit status: 0 if every script agrees, 1 if not. The scripts stay in
build/runner/random/, for tests/harness/firstdiff.py.
"""
import multiprocessing
import os
import random
import subprocess
import sys

HOME = "ref/micropolis-activity"
OUT = "build/runner/random"
REF = ["build/ref-gcc-O0/refsim", "-H", HOME,
       "-T", "ref/patches/headless/headless.tcl", "-r"]
PORT = ["build/runner/O0/portsim", "-H", HOME, "-r"]
TOOLS = ("res com ind fire query police wire dozer rail road chalk eraser "
         "stadium park seaport coal nuclear airport").split()
OPTIONS = ("autobudget autogoto autobulldoze disasters sound animation "
           "messages notices").split()
DISASTERS = "fire flood meltdown tornado earthquake monster".split()
FUNDS = "road fire police".split()
CITIES = sorted(f for f in os.listdir(HOME + "/cities") if f.endswith(".cty"))


def script(number):
    r = random.Random(number)
    frames = r.choice([300, 1500, 1500, 5000])
    lines = [
        "micropolis-script 1",
        "name random-%d" % number,
        r.choice(["start scenario %d" % r.randint(1, 8),
                  "start city " + (r.choice(CITIES) if r.random() < 0.9
                                   else "nothere.cty"),
                  "start generate %d" % r.randint(1, 3)]),
        "seed %d" % r.getrandbits(32),
        "frames %d" % frames,
        "every 100",
        "priority %d" % r.randrange(5),
        "speed %d" % r.randint(1, 3)]
    for name in OPTIONS:
        on = r.random() < (0.8 if name == "animation" else 0.5)
        lines.append("option %s %d" % (name, on))
    if r.random() < 0.8:
        lines.append("answer budget " + r.choice(["continue", "cancel"]))

    frame = 0
    x, y = 60, 50                       # the tile the editor starts on
    started = set()

    def add(text):
        lines.append("@%d %s" % (frame, text))

    def near():
        """A pixel of a tile that the editor shows."""
        tx = min(max(x + r.randint(-7, 6), 0), 119)
        ty = min(max(y + r.randint(-7, 6), 0), 99)
        return "%d %d" % (tx * 16 + r.randrange(16), ty * 16 + r.randrange(16))

    while True:
        frame += r.choice([0, 1, 1, 2, 5, 20, 100, 300])
        if frame >= frames:
            return "\n".join(lines) + "\n"
        what = r.random()
        if what < 0.60:
            if r.random() < 0.5:
                x, y = r.randrange(120), r.randrange(100)
                add("pan %d %d" % (x * 16, y * 16))
            # A long chalk stroke needs more room than its first 32 points.
            long = r.random() < 0.1
            add("tool " + ("chalk" if long else r.choice(TOOLS)))
            at = near()
            add(r.choice(["down ", "down ", "cdown "]) + at)
            for _ in range(r.randint(33, 90) if long else
                           r.choice([0, 0, 1, 3])):
                at = near()
                add("drag " + at)
                if r.random() < 0.3 and frame + 1 < frames:
                    frame += 1
            add("up " + at)
        elif what < 0.70:
            add("tax %d" % r.randrange(21))
        elif what < 0.76:
            add("option %s %d" % (r.choice(OPTIONS), r.randrange(2)))
        elif what < 0.82:
            add("disaster " + r.choice(DISASTERS))
        elif what < 0.86:
            add("priority %d" % r.randrange(5))
        elif what < 0.90:
            add("pause")
            add("tax %d" % r.randrange(21))
            add("resume")
        elif what < 0.92:
            add("speed %d" % r.randint(1, 3))
        elif what < 0.97:
            add("budget open")
            add("fund %s %d" % (r.choice(FUNDS), r.randrange(101)))
            if r.random() < 0.3:
                add("budget reset")
            add("budget " + r.choice(["continue", "cancel"]))
        else:
            city = r.choice(CITIES) if r.random() < 0.9 else "nothere.cty"
            kind = r.choice(["scenario %d" % r.randint(1, 8), "city " + city,
                             "generate %d" % r.randint(1, 3)])
            # The format allows four different cities.
            if kind.startswith("city"):
                started.add(city)
                if len(started) > 4:
                    continue
            add("start " + kind)
            if kind != "city nothere.cty":
                x, y = 60, 50           # a new game puts the editor back


def result(command, path):
    p = subprocess.run(command + [path], stdout=subprocess.PIPE,
                       stderr=subprocess.PIPE, universal_newlines=True)
    lines = [s for s in p.stdout.splitlines()
             if not s.startswith("# runner ")]
    if p.returncode != 0 or not lines or not lines[-1].startswith("E "):
        lines.append("failed, status %d: %s" % (p.returncode,
                                                p.stderr.strip()))
    return lines


def compare(number):
    path = "%s/random-%d.mps" % (OUT, number)
    with open(path, "w") as f:
        f.write(script(number))
    a, b = result(REF, path), result(PORT, path)
    if a == b and a[-1].startswith("E "):
        return None, a[-1].split()[3]
    for i in range(max(len(a), len(b))):
        one = a[i] if i < len(a) else "(nothing)"
        two = b[i] if i < len(b) else "(nothing)"
        if one != two:
            break
    return "%s\n  reference: %s\n  port:      %s" % (path, one, two), None


def main():
    first = int(sys.argv[1]) if len(sys.argv) > 1 else 1
    count = int(sys.argv[2]) if len(sys.argv) > 2 else 120
    os.makedirs(OUT, exist_ok=True)
    bad = done = 0
    with multiprocessing.Pool() as pool:
        for text, end in pool.imap_unordered(compare,
                                             range(first, first + count)):
            if text:
                bad += 1
                print("random: DIFFERENT: " + text)
            elif end == "done":
                done += 1
    print("random: %d scripts, %d the same (%d ran to their end), "
          "%d different" % (count, count - bad, done, bad))
    return 1 if bad or done == 0 else 0


if __name__ == "__main__":
    sys.exit(main())
