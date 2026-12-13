# tests/harness

The parts of the test harness that every runner shares. This is a protected
path (CLAUDE.md), so changes go through a reference PR.

| File | What it is |
| --- | --- |
| `mps.c`, `mps.h` | The test-script parser, the result file's chain, and SHA-256 (`docs/SCRIPT_FORMAT.md`). Strict C89; built into `refsim`, the ARM builds and, later, the port's runners. |
| `mps_test.c`, `Makefile` | The parser's unit test, native and `-m32`: `make -C tests/harness test`. |
| `golden.sh` | Golden traces: `verify` (Tier 1) and `generate` (CI only). See `tests/golden/CHANGELOG.md`. |
| `firstdiff.py` | The dump tool. |
| `dialogs.py` | Checks `refsim`'s budget, scenario end and auto-goto against `docs/STUB_SPEC.md` (Tier 1). |
| `compare/` | The function-level comparison of the original and the port, with its own README. |
| `plant.sh` | The dump tool's test, against a planted difference (Tier 1). |

## Runner flags

Every runner of test scripts takes these flags, as `refsim` does:

| Flag | Meaning |
| --- | --- |
| `-r file.mps` | Run the script and write its result file to stdout. |
| `-c file` | Write the call log: one line per logged UI call, `frame<TAB>call`. Lines whose call starts with `#` are the runner's comments, such as the script line each event comes from. |
| `-a` | Write an `F` line every frame, whatever the script's `every`. |
| `-D N -O file` | Write a state dump at the end of frame N (N at least 1), before the events listed at N: the state the chain covers for that frame. |

## Dump format

```
# micropolis-dump 1
# frame <N>
<name> <value>
...
# hash <state hash>
```

One line per value the state hash covers, in the order it hashes them.
Values are signed decimal at the width they are hashed with. Names are the
reference's variable names, with indices as `[x][y]` for maps, `[i]` for
arrays, and `sprite[k].` before a sprite's fields. The last line is the
state hash, which equals the `F` line's for frame N.

`tests/STATE_MANIFEST` defines the list (checksum format 1). `sprites` is
the number of sprites, and the two views' fields start with `editor.` and
`map.`. A `place` is written as its number. The port's dump must use the
same names and order.

## Dump tool

```
python3 tests/harness/firstdiff.py SCRIPT.mps --a 'CMD' [--a-dir DIR] \
    --b 'CMD' [--b-dir DIR]
```

`CMD` is a runner command without the flags above, run in `DIR`. The tool:

1. runs both with `-a -c` and finds the first frame whose `F` line differs;
2. reruns both with `-D` at that frame and lists every value that differs,
   grouped by name, then the first few;
3. shows the first call-log line that differs.

It exits with 0 if the runs match, 1 if they differ, and 2 if a runner
fails. Run it in the pinned container, for example:

```
container/run.sh python3 tests/harness/firstdiff.py \
  tests/scripts/m0c/smoke-city.mps \
  --a 'build/ref-gcc-O0/refsim -H ref/micropolis-activity -T ref/patches/headless/headless.tcl' \
  --b '<port runner>'
```

`plant.sh` is its test: it builds the reference with `GetCRVal` changed
by one (`s_zone.c:294`) and checks that the tool reports frame 436 and the
nine tiles of the zone centred on 59,41, and nothing else.
