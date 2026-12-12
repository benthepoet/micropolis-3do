#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Runs the mockup disc in Opera, presses R through every screen, and
requires each one to equal its PC picture exactly.
Usage: uicheck.py OPRUN CORE SYSDIR ISO PNGDIR OUTDIR"""
import glob
import os
import subprocess
import sys

FIRST, STEP = 600, 180        # frames to boot, and between presses
oprun, core, sysdir, iso, png, out = sys.argv[1:]
os.makedirs(out, exist_ok=True)
want = sorted(glob.glob(os.path.join(png, "*.rgb555")))
args = [oprun, "--core", core, "--system", sysdir, "--iso", iso,
        "--frames", str(FIRST + STEP * len(want)),
        "--log", os.path.join(out, "console.log")]
got = []
for i, p in enumerate(want):
    g = os.path.join(out, os.path.basename(p))
    if os.path.exists(g):
        os.remove(g)
    got.append(g)
    if i:
        args += ["--press", "%d:5:r" % (FIRST + STEP * (i - 1) + 1)]
    args += ["--shot", "%d:%s" % (FIRST + STEP * i, g)]
r = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                   universal_newlines=True)
bad = r.returncode != 0
if bad:
    print(r.stdout)
for p, g in zip(want, got):
    a = open(p, "rb").read()
    b = open(g, "rb").read() if os.path.exists(g) else b""
    n = sum(a[k:k + 2] != b[k:k + 2] for k in range(0, len(a), 2))
    print("%s: %s" % (os.path.basename(p)[:-7],
                      "identical" if n == 0 else "%d pixels differ" % n))
    bad = bad or n != 0
sys.exit(1 if bad else 0)
