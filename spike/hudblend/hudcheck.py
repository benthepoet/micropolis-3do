#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Runs the HUD test disc in Opera and compares pictures. At the start
view every version must equal its PC picture. Then the view moves: off
the tile grid to several heights, so rows of tiles cross the bars' edges
in different places, and to two corners past the map's edges. At each
stop the solid versions must match each other, and the three see-through
ones must match each other. One difference is allowed: past the map's
edge the dark versions fill with FillRect, which drops a colour's lowest
blue bit (0x865 is drawn as 0x864).
Usage: hudcheck.py OPRUN CORE SYSDIR ISO OUT"""
import os
import subprocess
import sys

oprun, core, sysdir, iso, out = sys.argv[1:]
MODES = ("none", "solid", "cut", "mixed", "dark", "darkrow")
WANT = dict(zip(MODES, ("none", "solid", "solid", "glass", "glass", "glass")))
FIRST = 3500                         # the timed runs are over by here
# (name, the presses that move there: frames held, button)
STOPS = (("start", ()), ("off1", ((10, "right"), (7, "down"))),
         ("off2", ((3, "right"), (1, "down"))), ("off3", ((1, "down"),)),
         ("off4", ((1, "down"),)),
         ("topleft", ((230, "left"), (230, "up"))),
         ("bottomright", ((450, "right"), (400, "down"))))
args, shots, t = [], [], FIRST


def press(n, b):
    global t
    args.extend(["--press", "%d:%d:%s" % (t, n, b)])
    t += n + 15


def shot(name):
    global t
    p = os.path.join(out, "got_%s.rgb555" % name)
    if os.path.exists(p):
        os.remove(p)
    args.extend(["--shot", "%d:%s" % (t, p)])
    shots.append(name)
    t += 5


shot("results")
press(5, "c")                        # hide the text
for stop, moves in STOPS:
    for n, b in moves:
        press(n, b)
    for m in MODES:
        shot(stop + "_" + m)
        press(5, "a")
log = os.path.join(out, "console.log")
r = subprocess.run([oprun, "--core", core, "--system", sysdir, "--iso", iso,
                    "--frames", str(t + 20), "--log", log] + args,
                   stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                   universal_newlines=True)
if r.returncode:
    sys.exit(r.stdout)
lines = [l for l in open(log, errors="replace") if l.startswith("hudblend:")]
sys.stdout.writelines(lines)
if not any("done" in l for l in lines):
    sys.exit("the timed runs did not finish")


def pic(name):
    return open(os.path.join(out, name + ".rgb555"), "rb").read()


bad, seen = 0, set()
for stop, _ in STOPS:
    seen.add(pic("got_%s_none" % stop))
    for m in MODES:
        a = pic("got_%s_%s" % (stop, m))
        if stop == "start":
            b = pic("want_" + WANT[m])
        else:
            b = pic("got_%s_%s" % (stop, {"solid": "solid", "glass": "mixed",
                                          "none": "none"}[WANT[m]]))
        edge = m in ("dark", "darkrow") and stop in ("topleft",
                                                     "bottomright")
        n = sum(a[k:k + 2] != b[k:k + 2]
                and not (edge and a[k:k + 2] == b"\x08\x64"
                         and b[k:k + 2] == b"\x08\x65")
                for k in range(0, len(a), 2))
        if n:
            print("%s, %s: %d pixels differ" % (stop, m, n))
            bad = 1
if len(seen) != len(STOPS):
    print("the view did not move between stops")
    bad = 1
if not bad:
    print("%d versions at %d places: all pictures as they should be"
          % (len(MODES), len(STOPS)))
sys.exit(bad)
