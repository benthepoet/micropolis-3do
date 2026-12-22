#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Tier 2 check on the 3DO test-mode disc (platform/testmode): the
scripts, run headless in Opera, give the PC reference's result files.

1. "Run all": each script's result file, cut from the debug output, must
   be identical to expected/<name>.res on the disc (the gcc -O0
   reference's), but for the line that names the runner, and the launcher
   must report MATCH for it.
2. The launcher's own tests, on the first script: a runner killed by
   an undefined instruction and a failed check at frame 40 must give
   CRASH and FAILED at frame 40, and a wrong "F 50" result line must
   give DIFFERENT from frame 50.
3. "Run the FZ-1 set": the scripts of scripts/TIER3, and no others, MATCH.
4. The screens say what they should, cell by cell: the menu; every page
   of results and the times, reached with Down and Up; and the running
   screen of smoke-scenario, whose result file has the time, funds and
   checksum of every frame. The font isn't in the repo: a character's
   shape is learned where it is first expected, must be the same
   everywhere else, and must differ from every other character's.
   Population is only checked to be a number, for no result line has it.
5. The screens are kept in OUTDIR as PNGs; CI keeps them as artifacts.

The runs are independent, and go at the same time.

Usage: scriptcheck.py OPRUN CORE TESTDIR OUTDIR [WALL [only]]
  TESTDIR  build/testmode: the ISO and disc/ from its make
  WALL     real-time limit for each emulator run, seconds (default 1500)
  only     part 1 alone: the rest needs the usual disc's scripts
Run it with: container/run.sh make -C tools/emu scriptcheck
"""
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

MENU_AT = 600          # the menu is up by this video frame
VIDEO_PER_FRAME = 12   # 3.4 measured on smoke-city: one state hash is 26 ms
RUNNING_AT = (1000, 1200, 1400)   # smoke-scenario runs from 610 to about 1740


def oprun(oprun_bin, core, iso, frames, keys, log, wall, extra=(), until=True):
    """Runs the disc, pressing the menu keys, and returns (status, text)."""
    sysdir = log[:-4] + ".sys"
    os.makedirs(sysdir, exist_ok=True)
    args = [oprun_bin, "--core", core, "--system", sysdir, "--iso", iso,
            "--frames", str(frames), "--wall-timeout", str(wall),
            "--log", log, "--last-shot", log[:-4] + ".rgb555"]
    if until:
        args += ["--until", "tm: done"]
    f = MENU_AT
    for k in keys:
        args += ["--press", "%d:2:%s" % (f, k)]
        f += 10
    p = subprocess.run(args + list(extra), stdout=subprocess.PIPE,
                       stderr=subprocess.STDOUT, universal_newlines=True)
    return p.returncode, p.stdout


# ---- screens: tm_launch.c's text, 36 columns of 8 dots, rows 9 apart ------

COLS, SAFE_X, SAFE_Y, ROW_H, LAST_ROW = 36, 16, 16, 9, 22
ALIKE = ("O0",)                # characters the font may draw alike
MONTHS = "Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec".split()
PARTS = ["0 valves, census", "1 map scan", "2 map scan", "3 map scan",
         "4 map scan", "5 map scan", "6 map scan", "7 map scan", "8 map scan",
         "9 census, tax", "10 decay, messages", "11 power",
         "12 pollution, land", "13 crime", "14 population",
         "15 fire, disaster", "Animated tiles"]
font = {}


def cell(d, row, col):
    out = []
    for y in range(SAFE_Y + row * ROW_H, SAFE_Y + row * ROW_H + ROW_H):
        for x in range(SAFE_X + 8 * col, SAFE_X + 8 * col + 8):
            v = (d[2 * (y * 320 + x)] << 8) | d[2 * (y * 320 + x) + 1]
            out.append((v & 31) > 15)
    return tuple(out)


def screen_error(path, want):
    """None if the screen's rows are the lines of want ({row: text}; the
    others blank, but for the drawing time on the last row), else what is
    wrong. '#' in want is any digit or a blank."""
    if not os.path.exists(path):
        return "no picture"
    d = open(path, "rb").read()
    new = {}
    digits = [font.get(c) for c in "0123456789 "]
    for row in range(LAST_ROW):
        text = want.get(row, "")[:COLS].upper().ljust(COLS)
        for col, ch in enumerate(text):
            c = cell(d, row, col)
            if ch == "#":
                if None in digits or c not in digits:
                    return "row %d, column %d: not a digit" % (row, col)
                continue
            have = font.get(ch, new.get(ch))
            if have is None:
                for other, shape in list(font.items()) + list(new.items()):
                    if shape == c and not any(ch in a and other in a
                                              for a in ALIKE):
                        return "row %d, column %d: %r where %r should be" % (
                            row, col, other, ch)
                new[ch] = c
            elif have != c:
                return "row %d, column %d: not %r of %r" % (row, col, ch, text)
    font.update(new)
    return None


def menu_rows(scripts, nset):
    lines = (["Run all %d scripts" % len(scripts)] + [s[8:] for s in scripts] +
             ["Crash test: bad instruction", "Crash test: failed check",
              "Test: wrong result line",
              "Run the FZ-1 set, %d scripts" % nset])
    want = {0: "Micropolis test mode", 1: "Up/Down: choose  A/B/C: run"}
    for i, l in enumerate(lines[:17]):
        want[3 + i] = "%s %s" % ("--" if i == 0 else "  ", l)
    return want


def result_pages(names, expected):
    """The pages of a run in which all of names match."""
    pages = []
    for at in range(0, len(names), 19):
        want = {0: "Micropolis test mode: results",
                1: "%d of %d match" % (len(names), len(names)),
                21: "Up/Down: more pages, times last"}
        for i, n in enumerate(names[at:at + 19]):
            chain = [l for l in expected[n].splitlines()
                     if l.startswith("E ")][0].split()[2]
            want[2 + i] = "%-16.16s %-8s MATCH" % (n, chain)
        pages.append(want)
    return pages


def times_rows(tm):
    """The page of times, from the launcher's "tm: time" lines."""
    want = {0: "Time per phase, ms", 1: "Phase               average   worst",
            21: "Up/Down: back to the results"}
    for i, part in enumerate(PARTS):
        head = "tm: time %s: average " % part
        line = [l for l in tm if l.startswith(head)]
        if len(line) != 1:
            return None
        a, w = [int(x.split()[0]) for x in line[0][len(head):].split("worst ")]
        want[2 + i] = "%-18s %4d.%02d %4d.%02d" % (
            part, a // 1000, a % 1000 // 10, w // 1000, w % 1000 // 10)
    return want


def running_error(path, name, res):
    """The running screen of a script with a result line for every frame:
    it shows the city as the frame before left it."""
    f = {int(l.split()[1]): l.split() for l in res.splitlines()
         if l.startswith("F ")}
    errors = []
    for n in range(64, max(f) + 1, 64):
        _, _, time, funds, state, _ = f[n - 1]
        time = int(time)
        errors.append(screen_error(path, {
            0: "Micropolis test mode", 2: "Running %s" % name,
            4: "Frame %d" % n,
            6: "Date        %s %d" % (MONTHS[time % 48 >> 2], time // 48 + 1900),
            7: "Funds       %s" % funds, 8: "Population  " + "#" * 10,
            9: "Checksum    %s" % state}))
        if errors[-1] is None:
            return None, n
    return " / ".join(sorted(set(errors))), 0


def results_in(log):
    """Result files in the debug output, by script name."""
    out, cur, name = {}, None, None
    with open(log, errors="replace") as f:
        for line in f:
            if line.startswith("# micropolis-result "):
                cur, name = [line], None
            elif cur is not None:
                cur.append(line)
                if line.startswith("# script "):
                    name = line.split()[2]
                if line.startswith("E ") or line.startswith("tm: "):
                    if line.startswith("tm: "):
                        cur.pop()
                    if name:
                        out[name] = "".join(cur)
                    cur = None
    return out


def compared(text):
    """A result file without the line that names its runner."""
    return "".join(l for l in (text or "").splitlines(True)
                   if not l.startswith("# runner "))


def tm_lines(log):
    with open(log, errors="replace") as f:
        return [l.rstrip("\n") for l in f if l.startswith("tm: ")]


def main():
    if len(sys.argv) < 5:
        sys.exit(__doc__)
    import struct
    import zlib

    def png(src):
        """The --last-shot picture as a PNG beside it, for review."""
        if not os.path.exists(src):
            return
        d = open(src, "rb").read()
        w, h = 320, 240
        rows = []
        for y in range(h):
            r = bytearray(b"\x00")
            for x in range(w):
                v = (d[2 * (y * w + x)] << 8) | d[2 * (y * w + x) + 1]
                r += bytes((((v >> 10) & 31) * 8, ((v >> 5) & 31) * 8,
                            (v & 31) * 8))
            rows.append(bytes(r))

        def chunk(t, b):
            return (struct.pack(">I", len(b)) + t + b +
                    struct.pack(">I", zlib.crc32(t + b) & 0xffffffff))
        with open(src[:-7] + ".png", "wb") as f:
            f.write(b"\x89PNG\r\n\x1a\n" +
                    chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) +
                    chunk(b"IDAT", zlib.compress(b"".join(rows))) +
                    chunk(b"IEND", b""))
    oprun_bin, core, tdir, out = sys.argv[1:5]
    wall = int(sys.argv[5]) if len(sys.argv) > 5 else 1500
    iso = os.path.join(tdir, "micropolis-test.iso")
    disc = os.path.join(tdir, "disc")
    os.makedirs(out, exist_ok=True)
    scripts = [l.strip() for l in open(os.path.join(disc, "scripts/LIST"))
               if l.strip()]
    names = [os.path.basename(s)[:-4] for s in scripts]
    expected = {n: open(os.path.join(disc, "expected", n + ".res")).read()
                for n in names}
    frames = 0
    for n in names:
        e = [l for l in expected[n].splitlines() if l.startswith("E ")]
        frames += int(e[0].split()[1]) if e else 0
    fail = 0

    only = sys.argv[6:] == ["only"]
    path = lambda tag: os.path.join(out, tag + ".rgb555")
    tier3 = [os.path.basename(l.strip())[:-4]
             for l in open(os.path.join(disc, "scripts/TIER3")) if l.strip()]
    npages = (len(names) + 18) // 19

    def turns(tag, keys):
        """Presses each key after the run, with a picture before the first
        and after each: TAG-0, TAG-1, ..."""
        args = ["--tail", str(60 * len(keys) + 20),
                "--shot", "+10:" + path(tag + "-0")]
        for i, k in enumerate(keys):
            args += ["--press", "+%d:2:%s" % (60 * i + 20, k),
                     "--shot", "+%d:%s" % (60 * i + 70, path(
                         "%s-%d" % (tag, i + 1)))]
        return args

    def start(tag, frames, keys, extra=(), until=True):
        return pool.submit(oprun, oprun_bin, core, iso, MENU_AT + frames, keys,
                           os.path.join(out, tag + ".log"), wall, extra, until)

    downs = lambda n: ["down"] * n + ["a"]
    most = 100 + VIDEO_PER_FRAME * frames
    pool = ThreadPoolExecutor(max_workers=min(4, os.cpu_count() or 1))
    runs = {"all": start("all", most, downs(0),
                         () if only else turns("all", ["down"] * (npages + 1)))}
    if not only:
        runs["set"] = start("set", most, ["up", "a"], turns("set", ["up"]))
        for i, tag in enumerate(("undef", "check", "diff")):
            runs[tag] = start(tag, 400 + VIDEO_PER_FRAME *
                              (40 if tag != "diff" else 900),
                              downs(len(names) + 1 + i))
        shots = ["--shot", "%d:%s" % (MENU_AT - 20, path("menu"))]
        for f in RUNNING_AT:
            shots += ["--shot", "%d:%s" % (f, path("running-%d" % f))]
        runs["running"] = start("running", RUNNING_AT[-1] - MENU_AT + 10,
                                downs(names.index("smoke-scenario") + 1),
                                shots, False)
    pool.shutdown()
    runs = {k: v.result() for k, v in runs.items()}
    for f in os.listdir(out):
        if f.endswith(".rgb555"):
            png(os.path.join(out, f))

    # 1. Run all.
    log = os.path.join(out, "all.log")
    rc, msg = runs["all"]
    if rc != 0:
        print("run all: emulator run failed (%d): %s" % (rc, msg.strip()))
        return 1
    got = results_in(log)
    tm = tm_lines(log)
    for n in names:
        res = got.get(n)
        if res is not None:
            with open(os.path.join(out, n + ".3do"), "w") as f:
                f.write(res)
        verdict = [l for l in tm if l.startswith("tm: result %s " % n)]
        if res and compared(res) == compared(expected[n]) and verdict and " MATCH " in verdict[0]:
            last = [l for l in res.splitlines() if l.startswith("E ")][0]
            print("%s: identical to the PC reference, %s" % (n, last))
        else:
            fail = 1
            print("%s: DIFFERENT (%s)" % (n, verdict[0] if verdict
                                          else "no launcher verdict"))
            a = compared(expected[n]).splitlines()
            b = compared(res).splitlines()
            for i in range(max(len(a), len(b))):
                x = a[i] if i < len(a) else "(none)"
                y = b[i] if i < len(b) else "(none)"
                if x != y:
                    print("  first difference at line %d:\n    pc:  %s\n    3do: %s"
                          % (i + 1, x, y))
                    break

    if only:
        return fail

    # 2. The launcher's own tests, entries after the scripts: bad
    #    instruction and failed check at frame 40, and a wrong "F 50"
    #    result line, each on the first script (smoke-city, every 50).
    first = names[0]
    for tag, want in (
            ("undef",
             "tm: result %s CRASH frame 40: " % first),
            ("check",
             "tm: result %s FAILED frame 40: portsim: fatal: planted check failed"
             % first),
            ("diff",
             "tm: result %s DIFFERENT first frame 50 " % first)):
        log = os.path.join(out, tag + ".log")
        rc, msg = runs[tag]
        verdict = [l for l in tm_lines(log) if l.startswith("tm: result ")]
        if rc == 0 and verdict and verdict[0].startswith(want):
            print("launcher test (%s): %s" % (tag, verdict[0][4:]))
        else:
            fail = 1
            print("launcher test (%s): WRONG: rc %d, %s" %
                  (tag, rc, verdict[0] if verdict else "no verdict"))

    # 3. The FZ-1's set.
    rc, msg = runs["set"]
    settm = tm_lines(os.path.join(out, "set.log"))
    ran = [l.split()[2] for l in settm if l.startswith("tm: result ") and
           " MATCH " in l]
    allran = [l for l in settm if l.startswith("tm: result ")]
    if rc == 0 and tier3 and sorted(ran) == sorted(tier3) and \
            len(allran) == len(ran):
        print("FZ-1 set: %d of %d MATCH" % (len(ran), len(tier3)))
    else:
        fail = 1
        print("FZ-1 set: WRONG: rc %d, %s" % (rc, allran))

    # 4. The screens. The results come before the running screens: they teach
    # every digit.
    checks = [("menu", menu_rows(scripts, len(tier3)))]
    pages = result_pages(names, expected)
    pages += [times_rows(tm), pages[0]]
    checks += [("all-%d" % i, w) for i, w in enumerate(pages)]
    inset = [n for n in names if n in tier3]
    checks += [("set-0", result_pages(inset, expected)[0]),
               ("set-1", times_rows(settm))]
    for tag, want in checks:
        err = "no tm: time lines" if want is None else \
            screen_error(path(tag), want)
        if err:
            fail = 1
        print("screen %s: %s" % (tag, "WRONG: " + err if err else "as expected"))
    for f in RUNNING_AT:
        err, n = running_error(path("running-%d" % f), "smoke-scenario",
                               expected["smoke-scenario"])
        if err:
            fail = 1
        print("screen running-%d: %s" % (f, "WRONG: " + err if err else
                                         "as expected at frame %d" % n))
    return fail


if __name__ == "__main__":
    sys.exit(main())
