#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Dump tool: find the first frame and the first values where two runners
disagree on a test script (CLAUDE.md, Testing: "Any mismatch is a stop").

    firstdiff.py SCRIPT.mps --a 'CMD' [--a-dir DIR] --b 'CMD' [--b-dir DIR]

CMD is a runner command that takes refsim's script flags (tests/harness/
README.md, "Dump tool"): -r script, -a, -c calllog, -D frame -O dump.
It runs in DIR (default: here). The tool:

1. runs both with an F line every frame and a call log, and finds the
   first frame whose F line differs;
2. reruns both, dumping the state at the end of that frame, and lists
   every value that differs, grouped by name;
3. shows the first call-log line that differs.

Exit status: 0 if the runs match, 1 if they differ, 2 on a usage or
runner error.
"""
import argparse
import os
import shlex
import subprocess
import sys
import tempfile


def run(cmd, cwd, args):
    argv = shlex.split(cmd) + args
    p = subprocess.run(argv, cwd=cwd, stdout=subprocess.PIPE,
                       stderr=subprocess.PIPE, universal_newlines=True)
    if p.returncode != 0:
        sys.stderr.write("firstdiff: runner failed: %s\n%s" %
                         (" ".join(argv), p.stderr))
        sys.exit(2)
    return p.stdout


def result_lines(text):
    """F lines by frame, and the E line."""
    frames, end = {}, None
    for line in text.splitlines():
        w = line.split()
        if w and w[0] == "F":
            frames[int(w[1])] = w[2:]
        elif w and w[0] == "E":
            end = line
    return frames, end


def read_calls(path):
    """Logged calls as (frame, text), without the runner's # comments."""
    out = []
    with open(path) as f:
        for line in f:
            frame, _, text = line.rstrip("\n").partition("\t")
            if not text.startswith("#"):
                out.append((frame, text))
    return out


def read_dump(path):
    names, values = [], {}
    with open(path) as f:
        for line in f:
            if line.startswith("#"):
                continue
            n, v = line.rsplit(" ", 1)
            names.append(n)
            values[n] = int(v)
    return names, values


def group(n):
    return n.split("[", 1)[0] if not n.startswith("sprite[") else \
        n.split(".", 1)[0]


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("script")
    ap.add_argument("--a", required=True)
    ap.add_argument("--b", required=True)
    ap.add_argument("--a-dir", default=".")
    ap.add_argument("--b-dir", default=".")
    ap.add_argument("--show", type=int, default=12,
                    help="differing values to list (default 12)")
    o = ap.parse_args()
    script = os.path.abspath(o.script)
    tmp = tempfile.mkdtemp(prefix="firstdiff.")
    runners = (("a", o.a, o.a_dir), ("b", o.b, o.b_dir))

    res = {}
    for tag, cmd, cwd in runners:
        calls = os.path.join(tmp, tag + ".calls")
        res[tag] = result_lines(run(cmd, cwd, ["-r", script, "-a",
                                               "-c", calls]))
    (fa, ea), (fb, eb) = res["a"], res["b"]
    name = os.path.basename(script)[:-4]
    print("script %s" % name)

    first = None
    for f in sorted(set(fa) | set(fb)):
        if fa.get(f) != fb.get(f):
            first = f
            break
    if first is None:
        if ea == eb:
            print("identical: %d frames, %s" % (len(fa), ea))
            return 0
        print("every frame is identical, but the runs end differently:")
        print("  a: %s\n  b: %s" % (ea, eb))
        return 1

    print("first difference: frame %d (frames before it are identical)"
          % first)
    cols = ("citytime", "funds", "state hash", "call-log hash")
    for tag, fr, e in (("a", fa, ea), ("b", fb, eb)):
        if first not in fr:
            print("  %s: no frame %d; it ended: %s" % (tag, first, e))
    if first in fa and first in fb:
        for c, x, y in zip(cols, fa[first], fb[first]):
            print("  %-14s %s" % (c, x if x == y else "%s (a)  %s (b)"
                                  % (x, y)))

        dumps = {}
        for tag, cmd, cwd in runners:
            d = os.path.join(tmp, tag + ".dump")
            run(cmd, cwd, ["-r", script, "-D", str(first), "-O", d])
            if not os.path.exists(d):
                sys.stderr.write("firstdiff: runner %s wrote no dump for "
                                 "frame %d\n" % (tag, first))
                return 2
            dumps[tag] = read_dump(d)
        (na, va), (nb, vb) = dumps["a"], dumps["b"]
        diff = [n for n in na if n in vb and va[n] != vb[n]]
        only_a = [n for n in na if n not in vb]
        only_b = [n for n in nb if n not in va]
        print("state at the end of frame %d: %d values differ"
              % (first, len(diff)))
        counts = {}
        for n in diff:
            counts[group(n)] = counts.get(group(n), 0) + 1
        for g in sorted(counts, key=lambda g: [group(n) for n in diff]
                        .index(g)):
            print("  %-18s %d" % (g, counts[g]))
        for n in diff[:o.show]:
            print("  %s: %d (a)  %d (b)" % (n, va[n], vb[n]))
        if len(diff) > o.show:
            print("  ... %d more" % (len(diff) - o.show))
        for tag, only in (("a", only_a), ("b", only_b)):
            if only:
                print("  only in %s: %s%s" % (tag, ", ".join(only[:6]),
                                              " ..." if len(only) > 6 else ""))

    ca = read_calls(os.path.join(tmp, "a.calls"))
    cb = read_calls(os.path.join(tmp, "b.calls"))
    for i in range(max(len(ca), len(cb))):
        x = ca[i] if i < len(ca) else ("-", "(end of log)")
        y = cb[i] if i < len(cb) else ("-", "(end of log)")
        if x != y:
            print("call log: first difference at call %d" % (i + 1))
            print("  a: frame %s: %s" % x)
            print("  b: frame %s: %s" % y)
            break
    else:
        print("call log: identical (%d calls)" % len(ca))
    return 1


if __name__ == "__main__":
    sys.exit(main())
