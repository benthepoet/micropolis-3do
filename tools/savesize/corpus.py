#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Make the cities the save compressor is measured on.

Copies the 32 bundled cities and scenarios, then runs each in refsim for
20, 50 and 100 game years, with disasters off and on, and
writes each result as the 27,120-byte city file that the original's
saveFile (s_fileio.c) would write. Run in the pinned container from the
repository root:

    python3 tools/savesize/corpus.py build/savesize/corpus
"""
import concurrent.futures
import glob
import os
import re
import shutil
import struct
import subprocess
import sys

UP = "ref/micropolis-activity"
REFSIM = ["build/ref-gcc-O0/refsim",
          "-T", "ref/patches/headless/headless.tcl"]
FRAMES_PER_YEAR = 48 * 16       # at speed 3 (docs/TIMEBASE.md)
YEARS = (20, 50, 100)
HISTORIES = ("ResHis", "ComHis", "IndHis", "CrimeHis", "PollutionHis",
             "MoneyHis")

SCRIPT = """micropolis-script 1
name {name}
start city {city}.cty
seed 7
frames {frames}
every {frames}
priority 4
speed 3
option autobudget 1
option autogoto 0
option autobulldoze 1
option disasters {disasters}
option sound 0
option animation 1
option messages 0
option notices 0
answer budget continue
"""


def city_bytes(path):
    """The city file for a state dump: s_fileio.c, saveFile."""
    values = {}
    with open(path) as dump:
        for line in dump:
            if not line.startswith("#"):
                name, value = line.split(None, 1)
                values[name] = value.strip()
    shorts = []
    for name in HISTORIES:
        shorts += [int(values["%s[%d]" % (name, i)]) for i in range(240)]
    misc = [int(values["MiscHis[%d]" % i]) for i in range(120)]

    def put_long(at, value):
        misc[at], misc[at + 1] = value >> 16, value & 0xffff

    put_long(50, int(values["TotalFunds"]))
    put_long(8, int(values["CityTime"]))
    for at, name in ((52, "autoBulldoze"), (53, "autoBudget"),
                     (54, "autoGo"), (55, "UserSoundOn"),
                     (56, "CityTax"), (57, "SimSpeed")):
        misc[at] = int(values[name])
    for at, name in ((58, "policePercent"), (60, "firePercent"),
                     (62, "roadPercent")):
        bits = int(values[name]) & 0xffffffff
        percent = struct.unpack(">f", struct.pack(">I", bits))[0]
        put_long(at, int(percent * 65536))
    shorts += misc
    shorts += [int(values["Map[%d][%d]" % (x, y)])
               for x in range(120) for y in range(100)]
    return struct.pack(">13560H", *[s & 0xffff for s in shorts])


def run(job):
    out, city, years, disasters = job
    name = "%s-%dy%s" % (city.replace("_", "-"), years,
                         "-dis" if disasters else "")
    base = os.path.join(out, name)
    frames = years * FRAMES_PER_YEAR
    with open(base + ".mps", "w") as script:
        script.write(SCRIPT.format(name=name, city=city, frames=frames,
                                   disasters=disasters))
    result = subprocess.run(REFSIM + ["-H", out + "/home", "-r", base + ".mps", "-D", str(frames),
                                      "-O", base + ".dump"],
                            capture_output=True, text=True)
    last = result.stdout.strip().splitlines()[-1:] or [result.stderr]
    if not re.match(r"E %d \w+ done$" % frames, last[0]):
        return "%s: no city, %s" % (name, last[0])
    with open(base + ".cty", "wb") as city:
        city.write(city_bytes(base + ".dump"))
    os.remove(base + ".dump")
    os.remove(base + ".mps")
    return None


def main():
    out = sys.argv[1]
    shutil.rmtree(out, ignore_errors=True)
    # A home whose cities include the scenario maps, loaded as plain
    # cities: as scenarios, most end in a loss within ten years.
    home = out + "/home"
    os.makedirs(home + "/cities")
    os.symlink(os.path.abspath(UP + "/res"), home + "/res")
    for path in glob.glob(UP + "/cities/*.cty"):
        shutil.copy(path, home + "/cities")
    for n in range(1, 9):
        shutil.copy("%s/res/snro.%d" % (UP, 111 * n),
                    "%s/cities/scenario%d.cty" % (home, n))
    jobs = []
    for path in sorted(glob.glob(home + "/cities/*.cty")):
        shutil.copy(path, out)
        stem = os.path.basename(path)[:-4]
        jobs += [(out, stem, years, disasters)
                 for years in YEARS for disasters in (0, 1)]
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
        for problem in pool.map(run, jobs):
            if problem:
                print(problem)
    shutil.rmtree(home)
    print("%d cities in %s" % (len(glob.glob(out + "/*.cty")), out))


if __name__ == "__main__":
    main()
