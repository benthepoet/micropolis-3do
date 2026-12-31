#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Checks the headless reference's dialogs and auto-goto against
docs/STUB_SPEC.md: the budget's events and standing answer (sections 3
and 12), winning and losing (section 4), a new city's level and a second
game (section 5)
and UIAutoGoto (section 7).

Run in the pinned container, after ref/build/crosscheck.sh or make -C
ref/build:

    container/run.sh python3 tests/harness/dialogs.py

Each case is a script written to build/dialogs/. Every case must give
the same result file on every reference build that exists.
"""
import os
import re
import struct
import subprocess
import sys

os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../.."))
OUT = "build/dialogs"
BUILDS = [b for b in ("gcc-O0", "gcc-O2", "clang-O0", "clang-O2")
          if os.path.exists("build/ref-%s/refsim" % b)]
failures = 0


def header(name, frames, start="scenario 1", autobudget=1, autogoto=0,
           disasters=0, extra=""):
    return ("micropolis-script 1\nname %s\nstart %s\nseed 7\nframes %d\n"
            "every 100000\npriority 2\nspeed 3\noption autobudget %d\n"
            "option autogoto %d\noption autobulldoze 1\n"
            "option disasters %d\noption sound 0\noption animation 1\n"
            "option messages 1\noption notices 1\n%s"
            % (name, start, frames, autobudget, autogoto, disasters, extra))


def run(name, text, dump=None):
    """Returns (E line, dump as {name: value}, call-log lines)."""
    mps = "%s/%s.mps" % (OUT, name)
    with open(mps, "w") as f:
        f.write(text)
    results = []
    for b in BUILDS:
        cmd = ["build/ref-%s/refsim" % b, "-H", "ref/micropolis-activity",
               "-T", "ref/patches/headless/headless.tcl", "-r", mps]
        if b == BUILDS[0]:
            cmd += ["-c", "%s/%s.calls" % (OUT, name)]
            if dump is not None:
                cmd += ["-D", str(dump), "-O", "%s/%s.dump" % (OUT, name)]
        p = subprocess.run(cmd, capture_output=True, text=True)
        if p.returncode or p.stderr:
            sys.exit("dialogs: %s: %s failed: %s" % (name, b, p.stderr))
        results.append(p.stdout)
    check(name + ": same on every build", len(set(results)), 1)
    values = {}
    if dump is not None:
        with open("%s/%s.dump" % (OUT, name)) as f:
            for line in f:
                k, _, v = line.rstrip("\n").rpartition(" ")
                values[k] = v
    with open("%s/%s.calls" % (OUT, name)) as f:
        calls = f.read().split("\n")
    return results[0].strip().split("\n")[-1], values, calls


def check(what, got, want):
    global failures
    ok = got == want
    if not ok:
        failures += 1
    print("%s %s%s" % ("ok  " if ok else "FAIL", what,
                       "" if ok else ": got %r, want %r" % (got, want)))


def ends(what, line, want):
    """The E line without its chain."""
    w = line.split(" ", 3)
    check(what, "%s %s" % (w[1], w[3]), want)


def frames_of(calls, name):
    """Frames, counted from 1, in which the simulation step made a UI call.
    The log numbers a call by the frames finished, so add 1. Calls made by
    sim_update(), after the count has moved, come out one too high."""
    return [int(c.split("\t")[0]) + 1 for c in calls
            if re.search(r"\t%s\b" % name, c)]


def percent(values, name):
    """A funding percentage, as `sim RoadFund` reads it back."""
    f = struct.unpack(">f", struct.pack(">I", int(values[name])))[0]
    return int(f * 100.0)


def main():
    if not BUILDS:
        sys.exit("dialogs: build the reference first")
    os.makedirs(OUT, exist_ok=True)

    # The yearly budget: no answer, one at its frame, a standing one.
    e, _, calls = run("none", header("none", 2000, autobudget=0))
    opened = frames_of(calls, "UISetSpeed 0")[-1]
    ends("yearly budget, no answer", e,
         "%d stopped no-pending-events" % opened)
    n = opened + 600
    a, _, _ = run("event", header("event", n, autobudget=0) +
                  "@%d budget continue\n" % opened)
    b, _, _ = run("standing", header("standing", n, autobudget=0,
                                     extra="answer budget continue\n"))
    ends("yearly budget, answered", a, "%d done" % n)
    check("standing answer equals the event", b, a)

    # Auto-budget on, but Bern runs out of money: the original turns it
    # off, says so, and opens the budget.
    e, _, _ = run("broke", header("broke", 8000, "scenario 4"))
    at = int(e.split()[1])
    ends("short of money, no answer", e,
         "%d stopped no-pending-events" % at)
    e, v, calls = run("broke-answer", header(
        "broke-answer", at + 100, "scenario 4",
        extra="answer budget continue\n"), at + 1)
    ends("short of money, answered", e, "%d done" % (at + 100))
    check("auto-budget was turned off", v["autoBudget"], "0")
    check("the budget opened once at that frame",
          frames_of(calls, "UISetSpeed 0").count(at), 1)

    # Funding is read back truncated, so each untouched cancel lowers it.
    t = ("@100 budget open\n@100 fund fire 71\n@100 tax 9\n"
         "@100 budget continue\n")
    _, v, _ = run("continue", header("continue", 200) + t, 101)
    check("continue keeps tax, fire, speed",
          (v["CityTax"], percent(v, "firePercent"), v["SimSpeed"]),
          ("9", 70, "3"))
    t += "@110 budget open\n@110 budget cancel\n"
    _, v, _ = run("cancel", header("cancel", 200) + t, 111)
    check("cancel lowers fire by 1 (BUG-004)",
          (v["CityTax"], percent(v, "firePercent")), ("9", 69))
    _, v, _ = run("reset", header("reset", 200) + "@100 budget open\n"
                  "@100 fund road 50\n@100 tax 20\n@100 budget reset\n"
                  "@100 fund police 25\n@100 option autobudget 0\n"
                  "@100 budget continue\n", 101)
    check("reset restores, and the budget stays open",
          (v["CityTax"], percent(v, "roadPercent"),
           percent(v, "policePercent"), v["autoBudget"]),
          ("7", 100, 25, "0"))
    e, _, _ = run("paused", header("paused", 200) + "@100 pause\n"
                  "@100 budget open\n@100 budget cancel\n")
    ends("a pause outlasts the budget", e,
         "100 stopped no-pending-events")

    # What isn't allowed, and when.
    for name, ev, line, why in (
            ("closed-fund", "@100 fund road 5\n", 17,
             "the budget is not open"),
            ("closed-answer", "@100 budget continue\n", 17,
             "the budget is not open"),
            ("open-pan", "@100 budget open\n@100 pan 900 800\n", 18,
             "the budget is open"),
            ("open-resume", "@100 budget open\n@100 resume\n", 18,
             "the budget is open"),
            ("open-twice", "@100 budget open\n@100 budget open\n", 18,
             "the budget is open"),
            ("open-later", "@100 budget open\n@101 tax 3\n", 18,
             "event after a budget with no answer")):
        e, _, _ = run(name, header(name, 200) + ev)
        ends(name, e, "100 stopped script-error line %d: %s" % (line, why))

    # With nobody playing, Hamburg is lost, and Boston is won if disasters
    # are on.
    e, _, calls = run("lose", header("lose", 6000, "scenario 3"))
    lost = frames_of(calls, "UILoseGame")
    check("losing happens once", len(lost), 1)
    ends("losing stops the run", e,
         "%d stopped no-pending-events" % lost[0])
    e, _, _ = run("lose-more", header("lose-more", 6000, "scenario 3") +
                  "@%d resume\n" % lost[0])
    ends("nothing follows losing", e,
         "%d stopped script-error line 17: event after losing" % lost[0])
    e, _, calls = run("win", header("win", 6000, "scenario 7", disasters=1))
    check("winning shows picture 100",
          len(frames_of(calls, "UIShowPicture 100")), 1)
    ends("winning plays on", e, "6000 done")

    # A new city starts at the script's level, with that level's money.
    for level, funds in ((1, "20000"), (2, "10000"), (3, "5000")):
        name = "level%d" % level
        _, v, _ = run(name, header(name, 2, "generate %d" % level), 1)
        check("generate %d: level and funds" % level,
              (v["GameLevel"], v["TotalFunds"]), (str(level - 1), funds))

    # Another game: after losing, out of a pause, and the same one again. It
    # starts at speed 3 with its own date, level and money.
    e, v, calls = run("again", header("again", lost[0] + 50, "scenario 3") +
                      "@%d start scenario 2\n" % lost[0], lost[0] + 1)
    ends("a game follows a lost one", e, "%d done" % (lost[0] + 50))
    check("it is San Francisco, in 1906", (v["ScenarioID"], v["CityTime"],
                                           v["SimSpeed"]), ("2", "290", "3"))
    for name, ev, want in (
            ("second", "start generate 3", ("0", "2", "5000")),
            ("second-same", "start scenario 1", ("1", "0", "5000")),
            ("second-city", "start city kobe.cty", ("0", "0", None))):
        _, v, calls = run(name, header(name, 200) + "@100 pause\n@100 %s\n"
                          % ev, 101)
        check(name + ": scenario, level and funds",
              (v["ScenarioID"], v["GameLevel"],
               want[2] and v["TotalFunds"]), want)
        check(name + ": a new game began at that frame",
              frames_of(calls, "UINewGame").count(101), 1)
    e, _, _ = run("open-start", header("open-start", 200) +
                  "@100 budget open\n@100 start scenario 2\n")
    ends("no game starts while the budget is open", e,
         "100 stopped script-error line 18: the budget is open")

    # Auto-goto: with the editor's switch on, the call also updates the
    # maps, which queues a screen update (UpdateDelayed). The camera doesn't
    # glide, so it never reports stopping.
    fire = "@50 disaster fire\n"
    _, _, calls = run("goto", header("goto", 200, "scenario 5") + fire)
    frame = frames_of(calls, "UIAutoGoto")[0] - 1     # from sim_update()
    for on in (0, 1):
        name = "goto%d" % on
        _, v, calls = run(name, header(name, 200, "scenario 5",
                                       autogoto=on) + fire, frame)
        check("auto-goto %s: screen update queued" % ("on" if on else "off"),
              v["UpdateDelayed"], str(on))
        check(name + ": UIDidStopPan not logged",
              frames_of(calls, "UIDidStopPan"), [])

    print("dialogs: %s" % ("%d FAILED" % failures if failures
                           else "all passed on " + ", ".join(BUILDS)))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
