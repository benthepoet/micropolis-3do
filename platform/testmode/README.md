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
  script's last `F` line. The screen is redrawn every 64 frames.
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

All in Opera.

| What | Figure |
| --- | --- |
| One state hash on the ARM60 | 26 ms (10 hashes timed at frame 5 of each script). Checksum format 0 took 531 ms. |
| One message round trip | 0.64 ms |
| One sim frame, overall | about 3.4 video frames, most of it the hash. smoke-city's 900 frames took about 3,100 video frames. The reference in the port's place took about 5,300. |
| Drawing (`docs/DRAWING.md`) | Worst: 25 ms for the running screen, redrawn every 64 frames; 25 ms for one line of results; 64 ms for the menu; 98 ms for the times. Each screen shows its worst. These are test screens, drawn only when they change, never during play. |

Time per phase over the FZ-1 set, in Opera, 2026-12-22. The FZ-1's own
figures go beside these when it has run.

| Phase | Average, ms | Worst, ms |
| --- | --- | --- |
| 0 valves, census | 2.3 | 40.5 |
| 1-8 map scan | 11.0 to 16.8 | 48.8 |
| 9 census, tax | 1.5 | 49.6 |
| 10 decay, messages | 7.0 | 8.7 |
| 11 power | 13.5 | 244.9 |
| 12 pollution, land value | 4.7 | 81.9 |
| 13 crime | 1.8 | 33.9 |
| 14 population | 3.4 | 66.3 |
| 15 fire, disasters | 0.6 | 8.4 |
| Animated tiles, every frame they run | 8.2 | 18.7 |

The averages are low where the speed setting makes a phase skip most of
its turns.

The chain covers every frame (`docs/SCRIPT_FORMAT.md`, section 5), so the
runner hashes the whole state, about 15,400 words, after each one. Most of
it is arrays, which the ARM60 reads a word at a time
(`tests/STATE_MANIFEST`, "Canonical form").

## Known limits

- **Colour.** The text is all white. `DrawText8` draws in white whatever
  the pen colour, at least in Opera, so the colours `tm_launch.c` asks
  for (green MATCH, red failures) don't show. The words carry the
  result.
- **Screens aren't compared pixel by pixel.** CI keeps each run's last
  screen (`tools/emu/scriptcheck.py`, `--last-shot`) for review, and
  checks the results through the `tm:` lines.

## On the FZ-1

`build/testmode/micropolis-test.iso` is the disc.

1. At the menu press Up once, to "Run the FZ-1 set", then A.
2. Wait for the results: about 16 minutes in Opera (57,000 video
   frames).
3. Record the count on the results page, and any script that doesn't say
   MATCH with everything its lines show.
4. Press Up once for the times, and record them.

The set (`TIER3` in the Makefile) has a new city, a scenario, every tool,
the budget window, a missing city file, a disaster and a lost scenario.
The other short scripts run only in Opera.
