#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Tier 2 check on the 3DO test-mode disc (platform/testmode): the
scripts, run headless in Opera, give the PC reference's result files.

1. "Run all": each script's result file, cut from the debug output,
   must be identical, but for the line that names the runner, to expected/<name>.res on the disc (the gcc -O0
   reference's, made with the same arguments), and the launcher must
   report MATCH for it.
2. The launcher's own tests, on the first script: a runner killed by
   an undefined instruction and a failed check at frame 40 must give
   CRASH and FAILED at frame 40, and a wrong "F 50" result line must
   give DIFFERENT from frame 50.
3. The last screen of each run is kept in OUTDIR for review (all.png,
   undef.png, check.png, diff.png); CI keeps them as artifacts.

Usage: scriptcheck.py OPRUN CORE SYSTEMDIR TESTDIR OUTDIR [WALL [only]]
  TESTDIR  build/testmode: the ISO and disc/ from its make
  WALL     real-time limit for each emulator run, seconds (default 1500)
  only     part 1 alone: the launcher's tests need smoke-city on the disc
Run it with: container/run.sh make -C tools/emu scriptcheck
"""
import os
import subprocess
import sys

MENU_AT = 600          # the menu is up by this video frame
VIDEO_PER_FRAME = 12   # 6 measured on smoke-city: one state hash is 26 ms


def oprun(oprun_bin, core, sysdir, iso, frames, downs, log, wall):
    args = [oprun_bin, "--core", core, "--system", sysdir, "--iso", iso,
            "--frames", str(frames), "--wall-timeout", str(wall),
            "--log", log, "--until", "tm: done",
            "--last-shot", log[:-4] + ".rgb555"]
    f = MENU_AT
    for _ in range(downs):
        args += ["--press", "%d:2:down" % f]
        f += 10
    args += ["--press", "%d:2:a" % f]
    p = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                       universal_newlines=True)
    return p.returncode, p.stdout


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
    if len(sys.argv) < 6:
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
    oprun_bin, core, sysdir, tdir, out = sys.argv[1:6]
    wall = int(sys.argv[6]) if len(sys.argv) > 6 else 1500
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

    # 1. Run all.
    log = os.path.join(out, "all.log")
    rc, msg = oprun(oprun_bin, core, sysdir, iso,
                    MENU_AT + 100 + VIDEO_PER_FRAME * frames, 0, log, wall)
    if rc != 0:
        print("run all: emulator run failed (%d): %s" % (rc, msg.strip()))
        return 1
    png(log[:-4] + ".rgb555")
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

    if sys.argv[7:] == ["only"]:
        return fail

    # 2. The launcher's own tests, entries after the scripts: bad
    #    instruction and failed check at frame 40, and a wrong "F 50"
    #    result line, each on the first script (smoke-city, every 50).
    first = names[0]
    for downs, tag, want in (
            (len(names) + 1, "undef",
             "tm: result %s CRASH frame 40: " % first),
            (len(names) + 2, "check",
             "tm: result %s FAILED frame 40: portsim: fatal: planted check failed"
             % first),
            (len(names) + 3, "diff",
             "tm: result %s DIFFERENT first frame 50 " % first)):
        log = os.path.join(out, tag + ".log")
        rc, msg = oprun(oprun_bin, core, sysdir, iso,
                        MENU_AT + 400 + VIDEO_PER_FRAME * (40 if tag != "diff"
                                                           else 900),
                        downs, log, wall)
        png(log[:-4] + ".rgb555")
        verdict = [l for l in tm_lines(log) if l.startswith("tm: result ")]
        if rc == 0 and verdict and verdict[0].startswith(want):
            print("launcher test (%s): %s" % (tag, verdict[0][4:]))
        else:
            fail = 1
            print("launcher test (%s): WRONG: rc %d, %s" %
                  (tag, rc, verdict[0] if verdict else "no verdict"))
    return fail


if __name__ == "__main__":
    sys.exit(main())
