#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Turn a pace-probe log into rates per (priority, speed) setting.

Input lines: t_ms sim_loops Fcycle Spdcycle CityTime SimSpeed sim_delay
sim_skips. A segment is a run of samples with the same SimSpeed,
sim_delay and sim_skips; its first SETTLE seconds are dropped. Rates:

  frames/s  sim_loops per second (one sim_loop per Tk timer firing)
  steps/s   Simulate() calls per second (Fcycle, mod 1024)
  s/year    seconds per game year: 768 steps (48 CityTime ticks of 16)
  ticks     CityTime ticks in the window; should be about steps/16

Standard library only. Usage: pace.py LOG [SETTLE_S]
"""
import sys

PRIORITY = {500000: 0, 100000: 1, 25000: 2, 5000: 3, 5: 4}


def main():
    path = sys.argv[1]
    settle = float(sys.argv[2]) if len(sys.argv) > 2 else 3.0
    rows = []
    with open(path) as f:
        for line in f:
            p = line.split()
            if len(p) == 8:
                rows.append([int(x) for x in p])
    segs = []
    for r in rows:
        key = (r[5], r[6], r[7])
        if r[5] == 0:          # paused or not started
            continue
        if not segs or segs[-1][0] != key:
            segs.append((key, []))
        segs[-1][1].append(r)

    print("| Priority | sim_delay | skips | Speed | frames/s | steps/s | s/year | measured s | ticks (steps/16) |")
    print("| --- | --- | --- | --- | --- | --- | --- | --- | --- |")
    for (speed, delay, skips), s in segs:
        t0 = s[0][0] + settle * 1000
        s = [r for r in s if r[0] >= t0]
        if len(s) < 2:
            continue
        a, b = s[0], s[-1]
        dt = (b[0] - a[0]) / 1000.0
        loops = b[1] - a[1]
        steps = 0
        for x, y in zip(s, s[1:]):
            steps += (y[2] - x[2]) % 1024
        ticks = b[4] - a[4]
        prio = PRIORITY.get(delay, "?")
        fps = loops / dt
        sps = steps / dt
        spy = 768.0 / sps if sps else float("inf")
        print("| %s | %d us | %d | %d | %.1f | %.1f | %.1f | %.0f | %d (%.1f) |"
              % (prio, delay, skips, speed, fps, sps, spy, dt, ticks,
                 steps / 16.0))


if __name__ == "__main__":
    main()
