# tools/emu: headless emulator runner

`oprun` runs a 3DO disc image in the Opera libretro core with no window
and no sound, for the Tier 2 emulator tests (PORT_PLAN, Test tiers). It
presses controller buttons on given frames, saves the screen on given
frames, and passes the 3DO program's debug output (`printf`) through to
stderr or a log file, which is how a test program reports its results.

```sh
container/build.sh                    # once: image r4 has the Opera core
container/run.sh make -C tools/emu    # build/emu/oprun

container/run.sh build/emu/oprun --core /opt/opera/opera_libretro.so \
  --system build/emu/sys --iso build/m1/micropolis-m1.iso --frames 700 \
  --press 620:3:c --shot 660:build/emu/screen.rgb555 --log build/emu/log.txt
```

Options are listed at the top of `oprun.c`. `--last-shot PATH` saves
the picture when the run ends, for runs that end on `--until`; `--tail N`
runs N more frames after it, with presses and shots at `+K`. Frames are video frames at
60 Hz, counted from 1. Button names are the 3DO's: `up down left right a
b c p x l r`. A screen is saved as 320 x 240 big-endian `0RRRRRGGGGGBBBBB`
values, the 3DO frame buffer's format, which `tools/m1/render.py` also
writes, so the two compare with `cmp`.

oprun sets three core options unless told otherwise: debug output on
(`opera_kprint`), a fixed random seed (`opera_random_seed=0x00000000`)
so runs repeat exactly, and 8-bit output (`opera_vdlp_pixel_format`),
from which the top 5 bits of each channel are the 3DO's own.

## No BIOS needed

Opera boots discs with its built-in boot ROM, trapexit's open
[opera-boot](https://github.com/trapexit/opera-boot) (GPL-2.0-only).
The disc's own Portfolio OS then starts as usual. So the tests need no
3DO BIOS file. On 2026-12-10 the M1 frame-buffer check gave the same
result, all 5 screens pixel-identical to the PC render, with the
built-in boot ROM and with a real FZ-1 BIOS (`--opt
opera_bios=panafz1.bin`, run locally, never committed).

## Opera's black

The cel engine never writes pure black unless a cel has `CCB_NOBLK`
set: it writes "near black" (red 1 of 31) instead, because the display
shows a frame-buffer pixel of exactly 0 as the background colour. Opera
models this (`opera_madam.c`, `RGB15_NEAR_BLACK`). Found by the first
use of oprun, the M1 frame-buffer check; the M1 map view sets
`CCB_NOBLK`.

## The core

The image builds Opera at a pinned commit from source
(`container/Dockerfile`; `/opt/opera/COMMIT`) and keeps the core,
`libretro.h` and Opera's licence. Opera is a test tool only and is never
on a release disc.

## Tier 2 check: the speed-test disc

`container/run.sh make -C tools/emu speedcheck` builds the M0a
speed-test disc (`spike/fz1speed`), runs menu entries in Opera, and
requires each run's state lines (a `frame citytime funds hash` line
every game year, with the header and stop lines) to equal the gcc -O0
PC reference's for the same arguments, line for line. That disc is the
reference sim compiled by Norcroft for the 3DO, so this checks the 3DO
compiler and runtime against the PC build. Default entries are
Scenarios 1-8 (about 7 minutes); pick others with a make variable on
the command line, which reaches the container where an exported
variable does not: `container/run.sh make -C tools/emu speedcheck
ENTRIES="Scenario 1,City kobe.cty"`.

oprun's `--until "rt: exit"` ends each run when the program exits, which
is when its buffered output reaches the log. `--wall-timeout` (from
Opera's own test harness, `tools/test_harness.c`) ends a run that takes
too long in real time, exit 4, so a hung program fails in minutes
rather than at the CI job's 60-minute limit; speedcheck gives each run
20 minutes (`WALL=1200`, about 10 times the longest run on a CI
runner). A check with a reference
run at a different seed fails, with the first differing lines shown.

## The long scripts

`container/run.sh make -C tools/emu longcheck SHARD=0 SHARDS=13` builds a
test-mode disc of one part of `tests/scripts/long`, every 13th script from
the first, and checks it as below, without the launcher's own tests.
`.github/workflows/long.yml` runs all 13 parts each week and by hand.

## Tier 2 check: the test-mode disc

`container/run.sh make -C tools/emu scriptcheck` builds the test-mode
disc (`platform/testmode`) and runs `scriptcheck.py`:

- "Run all" in Opera. Each script's result file, cut from the debug
  output, must be identical to the PC reference's for the same `-H` path
  and script, but for the `# runner` line, and the launcher must report
  MATCH.
- The launcher's own tests: a runner killed by an undefined
  instruction, and a failed check, each at frame 40, must give CRASH and
  FAILED with that frame. A wrong `F 50` result line must give
  DIFFERENT from frame 50.
- "Run the FZ-1 set" runs the scripts of `scripts/TIER3`, all MATCH.
- The menu, every page of results, the times and the running screen show
  the text they should, cell by cell (the top of `scriptcheck.py` says
  how).
- The screens are saved as PNGs, and CI keeps them.

The runs go at the same time, four at most.

The runner is the port (`platform/testmode/README.md`). A sim frame takes
about 3.4 video frames, because the runner hashes the whole state after
every frame.
