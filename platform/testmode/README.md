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
| `tmrun` | `tm_child.c` | The runner. It runs one script and sends its output and its frames to the launcher (`tm_msg.h`). |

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
  error has failed a check, and its error line is the check. Either way
  the screen shows the script, the frame that was running, and the line.
  - The frame is the one that was running: frame N is the Nth call of
    `SimFrame`.
  - `refsim`'s own messages count completed frames, so `hl_fatal` at
    frame 40 says "(frame 39)".
- **Matching.** The launcher compares each result line with
  `expected/<name>.res` as it arrives. It reports MATCH, or "DIFFERENT
  from frame N", where N is the first `F` line that differs. That is
  exact to the script's `every`; the dump tool finds the exact frame and
  value on the PC (`tests/harness/README.md`).
- **The result file** also goes to the debug output (`kprintf`), which
  is how `scriptcheck.py` gets it out of Opera. Each launcher verdict is a
  `tm:` line, and `tm: done` ends a run.
- **Paths.** The disc keeps the PC's relative paths
  (`ref/micropolis-activity`, `ref/patches/headless/headless.tcl`,
  `scripts/<group>/<name>.mps`). That matters because the call log
  hashes the `-H` path (`docs/SCRIPT_FORMAT.md`, section 7).
  `expected/` is made by the gcc -O0 reference from the disc directory,
  with the same arguments.
- **No writes.** Test mode never writes: no NVRAM, no files. A write is
  refused, and the runner says so once on the console ("tmrun: file
  write refused"), so the launcher shows it.
- **Limits fail loudly.** A `scripts/LIST` of more than 32 scripts is
  reported on the menu and as a `tm:` line. An expected file of more
  than 1,200 lines fails that script ("expected file over 1200 lines").
  A results table too long for the screen ends with "... N more: see
  the tm: lines".

In M0c the runner is the reference itself, `refsim` built by Norcroft as
`spike/fz1speed` builds it, with `SimFrame` renamed so that `tm_child.c`
sees each frame. When `core/` exists, the port's runner replaces it and
the launcher stays.

## Menu

| Entry | What it does |
| --- | --- |
| Run all N scripts | Each script in `scripts/LIST` order, then a table of results. |
| One script | That script, then its result. |
| Crash test: bad instruction | The first script, with an undefined instruction run as frame 40 starts. The expected report is CRASH at frame 40. |
| Crash test: failed check | The first script, with `hl_fatal` (the reference's assert) called at frame 40. The expected report is FAILED at frame 40 with the check's message. |
| Test: wrong result line | The first script, with the last digit of its `F 50` line changed as it is printed. The expected report is DIFFERENT from frame 50. The chain is unaffected, because only the printed line changes. |

## Measured

All in Opera.

| What | Figure |
| --- | --- |
| One state hash on the ARM60 | 26 ms (10 hashes timed at frame 5 of each script). Checksum format 0 took 531 ms. |
| One message round trip | 0.64 ms |
| One sim frame, overall | about 6 video frames. smoke-city's 900 frames took about 5,300 video frames, 12 s of wall time. |
| Drawing (`docs/DRAWING.md`) | 16 ms for the running screen, redrawn every 64 frames; 35 ms for the results screen, drawn once. Each screen shows its worst. These are test screens, drawn only when they change, never during play. |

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

Not run yet. The disc is `build/testmode/micropolis-test.iso`. Choose
"Run all" and wait for the table; each MATCH line shows the chain that
Tier 3 records.
