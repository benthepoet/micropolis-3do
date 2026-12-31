# platform/testmode: the 3DO test-mode disc

PORT_PLAN, "Test tiers" and "Crash display". The disc runs the test
scripts (`docs/SCRIPT_FORMAT.md`) on the 3DO and shows, for each one, its
chained checksum and whether it matches the PC reference. When a script
fails it shows the script, the frame and the failing check. Tier 2 runs
it in Opera on every PR (`tools/emu/scriptcheck.py`). Tier 3 runs it on
the FZ-1. The disc leaves out the long scripts (`tests/scripts/long`),
which take the emulator minutes each; `SCRIPTS=...` on `make`'s command
line builds a disc of other scripts.

```sh
container/run.sh make -C platform/testmode       # build/testmode/micropolis-test.iso
container/run.sh make -C tools/emu scriptcheck    # Tier 2
```

## How it works

| Program | Source | Role |
| --- | --- | --- |
| `LaunchMe` | `tm_launch.c` | The menu, the results and the crash display. It owns the screen and the pad. |
| `tmrun` | `tm_child.c` and the port | The runner. It runs one script and sends its output, its frames and its times to the launcher (`tm_msg.h`). |

The port in `tmrun` is `core/`, `platform/game/` and the script runner of
`platform/runner/`: the same sources that Tier 1 checks on the PC,
compiled by Norcroft. Its C runtime is `spike/armrefsim`'s.

- **A fresh runner per script.** The launcher starts `tmrun` with
  `LoadProgram` for each script, so every script starts from a clean
  process, as each `refsim` run on the PC does. The runner's memory goes
  back to Portfolio when it ends.
- **Messages.** The runner sends each console line, and the number of
  each frame as it starts, in a Portfolio message, then waits for the
  reply. A round trip takes 0.64 ms in Opera.
- **The crash display.** A runner that ends without exiting (an abort,
  an undefined instruction) is a crash: the launcher gets
  `SIGF_DEADTASK` and never saw `rt: exit`. A runner that exits with an
  error has failed a check (`GameFatal`), and its error line is the check. Either way
  the screen shows the script, the frame that was running, and the line.
  - The frame is the one that was running: frame N is the Nth call of
    `SimFrame`.
  - The runner's own messages count completed frames, so `GameFatal` at
    frame 40 says "(frame 39)".
- **Matching.** The launcher compares each result line with
  `expected/<name>.res` as it arrives. It reports MATCH, or "DIFFERENT
  from frame N", where N is the first `F` line that differs. That is
  exact to the script's `every`; the dump tool finds the exact frame and
  value on the PC (`tests/harness/README.md`). The `# runner` line names
  the program that wrote the file, so it isn't compared
  (`docs/SCRIPT_FORMAT.md`, section 5).
- **The result file** also goes to the debug output (`kprintf`), which
  is how `scriptcheck.py` gets it out of Opera. Each launcher verdict is a
  `tm:` line, and `tm: done` ends a run.
- **The city, while a script runs.** The running screen shows the date,
  funds, population and checksum. The checksum is the state hash of the
  script's last `F` line, so it can be older than the rest by up to the
  script's `every`. The screen is redrawn every 64 frames.
- **Times.** The runner times each of the 16 phases of a step
  (`docs/TIMEBASE.md`) and the tiles' animation, without the state hash
  and without its messages. A frame in which the speed setting skips the
  step isn't counted. The last page of results shows the average and the
  worst of every script that ran, and each is a `tm: time` line.
- **Paths.** The disc keeps the PC's relative paths
  (`ref/micropolis-activity`, `scripts/<group>/<name>.mps`). That matters
  because the call log hashes the `-H` path (`docs/SCRIPT_FORMAT.md`,
  section 7). `expected/` is made by the gcc -O0 reference with the same
  `-H` path and scripts.
- **No writes.** Test mode never writes: no NVRAM, no files. A write is
  refused, and the runner says so once on the console ("tmrun: file
  write refused"), so the launcher shows it.
- **Limits fail loudly.** A `scripts/LIST` of more than 32 scripts is
  reported on the menu and as a `tm:` line. An expected file of more
  than 1,200 lines fails that script ("expected file over 1200 lines").
  Results too long for one screen go on to the next page.

## Menu

| Entry | What it does |
| --- | --- |
| Run all N scripts | Each script in `scripts/LIST` order, then a table of results. |
| One script | That script, then its result. |
| Crash test: bad instruction | The first script, with an undefined instruction run as frame 40 starts. The expected report is CRASH at frame 40. |
| Crash test: failed check | The first script, with `GameFatal` (the port's assert) called at frame 40. The expected report is FAILED at frame 40 with the check's message. |
| Test: wrong result line | The first script, with the last digit of its `F 50` line changed as it is printed. The expected report is DIFFERENT from frame 50. The chain is unaffected, because only the printed line changes. |
| Run the FZ-1 set | The scripts in `scripts/TIER3`, then the results. It is the last entry, so one press of Up reaches it. |

After a run, Up and Down turn the pages: the results, then the times.

## Measured

In Opera, unless it says otherwise.

| What | Figure |
| --- | --- |
| One state hash on the ARM60 | 26 ms (10 hashes timed at frame 5 of each script). Checksum format 0 took 531 ms. |
| One message round trip | 0.64 ms |
| One sim frame, overall | about 3.4 video frames, most of it the hash. smoke-city's 900 frames took about 3,100 video frames. The reference in the port's place took about 5,300. |
| Drawing (`docs/DRAWING.md`) | Worst: 25 ms for the running screen, redrawn every 64 frames; 97 ms for a full page of results; 66 ms for the menu; 98 ms for the times. On the FZ-1: 83 ms for the 15 results, 102 ms for the times. Each screen shows its worst. These are test screens, drawn only when they change, never during play. |

Time per phase over the FZ-1 set, in ms, 2026-12-22, in Opera and on the
FZ-1. The last column is the worst over the 52 long scripts (50 years
each), in Opera (CI run 51158097578, on this disc's code).

| Phase | Average, Opera | Average, FZ-1 | Worst, Opera | Worst, FZ-1 | Worst, long scripts |
| --- | --- | --- | --- | --- | --- |
| 0 valves, census | 2.3 | 2.19 | 40.2 | 40.46 | 41.0 |
| 1-8 map scan | 10.5 to 15.9 | 10.35 to 15.74 | 48.8 | 48.27 | 55.4 |
| 9 census, tax | 1.5 | 1.49 | 49.6 | 49.00 | 113.6 |
| 10 decay, messages | 7.0 | 6.96 | 8.7 | 9.05 | 9.2 |
| 11 power | 12.6 | 12.50 | 244.9 | 243.76 | 244.9 |
| 12 pollution, land value | 4.6 | 4.60 | 81.8 | 81.64 | 90.5 |
| 13 crime | 1.8 | 1.76 | 33.9 | 34.12 | 36.1 |
| 14 population | 3.4 | 3.33 | 66.6 | 65.48 | 66.4 |
| 15 fire, disasters | 0.6 | 0.59 | 8.4 | 8.32 | 102.6 |
| Animated tiles, every frame they run | 7.9 | 7.97 | 18.0 | 18.41 | 40.2 |

Opera is within about 5% of the FZ-1 on every line. The slowest
phase, the power scan, takes no longer in the 50-year scripts than in the
FZ-1 set. A whole step also animates the tiles and moves the sprites
(`docs/TIMESLICE.md`, "The target for the slowest step").

The averages count every turn of a phase, and phases 11 to 15 scan only
on some of their turns (at speed 3, power on 1 in 5). An average there is
not the cost of one scan; the worst is the figure to design with.

The chain covers every frame (`docs/SCRIPT_FORMAT.md`, section 5), so the
runner hashes the whole state, about 15,400 words, after each one. Most of
it is arrays, which the ARM60 reads a word at a time
(`tests/STATE_MANIFEST`, "Canonical form").

## Known limits

- **Colour.** The text is all white. `DrawText8` draws in white whatever
  the pen colour, at least in Opera, so the colours `tm_launch.c` asks
  for (green MATCH, red failures) don't show. The words carry the
  result.
- **What CI doesn't check on the screens.** `tools/emu/scriptcheck.py`
  compares the menu, the results, the times and the running screen with
  the text they should show. It leaves out the drawing time, the crash
  and failure screens (whose `tm:` lines it checks), and the population's
  value, which no result line has. CI keeps every picture.

## On the FZ-1

`build/testmode/micropolis-test.iso` is the disc.

1. At the menu press Up once, to "Run the FZ-1 set", then A.
2. Wait for the results: about 17 minutes in Opera (60,000 video
   frames).
3. Record the count on the results page, and any script that doesn't say
   MATCH with everything its lines show.
4. Press Up once for the times, and record them.

The set (`TIER3` in the Makefile) has a new city, a scenario, every tool,
the budget window, a missing city file, a disaster, a lost scenario and one
game after another.
The other short scripts run only in Opera.

### Results

| Date | Milestone | Disc | Result |
| --- | --- | --- | --- |
| 2026-12-22 | M2 | `main` at 395f5e0, sha256 `66b78d55...` | **15 of 15 MATCH** |

Run by the owner. The hardware checklist (PORT_PLAN, "Milestones"), for a
milestone whose only display is this disc's text:

| Item | 2026-12-22 |
| --- | --- |
| Inside the safe area, readable on a CRT | Yes, in the owner's photos of the results and the times |
| Checksums | 15 of 15 |
| Flicker, load times, controller feel | Not reported. This disc has no moving picture; M3's checklist asks for all three. |

The checksums in the photo are the end lines of the
golden traces:

| Script | Checksum | Script | Checksum |
| --- | --- | --- | --- |
| smoke-city | 77336c40 | tools-airport | 13590516 |
| smoke-scenario | fda06ae7 | tools-big | b150edc9 |
| smoke-tools | 76f6a9a7 | tools-chalk | 61685491 |
| budget-menu | 57782648 | tools-drags | e97d2cfd |
| city-missing | 202c6790 | tools-edges | 7dc46de0 |
| disasters-yokohama | 37fb2c5c | tools-overlap | 6d16b8e3 |
| level-3 | 0023cfa3 | tools-small | c4b43145 |
| lost | 4ed1a638 | | |
