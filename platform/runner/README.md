# platform/runner: the port's script runner

`portsim` runs a test script (`docs/SCRIPT_FORMAT.md`) on the ported core
and writes its result file. It is Tier 1's trace test: the result must
equal the golden trace, which holds the original's state and UI calls at
every frame.

```sh
container/run.sh make -C platform/runner          # build/runner/O0/portsim, O2/portsim
container/run.sh make -C platform/runner check    # every script against its golden trace
container/run.sh make -C platform/runner random   # 120 random scripts against refsim
container/run.sh make -C platform/runner random FIRST=5000 COUNT=300
```

It takes the flags every runner takes (`tests/harness/README.md`): `-r`,
`-c`, `-a`, `-D` and `-O`. `-H` names the folder with the original's `res`
and `cities`.

## What is where

| File | What it does |
| --- | --- |
| `../game/clock.c` | The virtual clock, its timers and the idle queue (`docs/TIMEBASE.md`, section 3). |
| `../game/calls.c` | The call log, and the UI calls that do nothing to the core. |
| `../game/view.c` | The core's two views, where the editor looks, and chalk lines. |
| `../game/game.c` | What the original's Tcl does to the simulation: starting a game, the budget, tools, pause, disasters. |
| `runner.c` | The script: its events, its frames and the result file. |
| `statehash.c` | The state hash and the dump, from `tests/STATE_MANIFEST`. |
| `host.c` | Files, memory and strings, from the C library. |

`platform/game/` is the game's own code, not the test's. It has no 3DO or
OS calls, and the 3DO's game will use it, so the traces test the calls
that the player's inputs will make. It draws nothing yet.

`headless.tcl` and `driver.c` (`ref/patches/headless/`) are the
reference's versions of the same things. The port's are written from the
original's Tcl and C and from `docs/STUB_SPEC.md`, and share only the list
of hashed values (`statelist.h`) and the script parser
(`tests/harness/mps.c`) with them.

## When a trace differs

```sh
container/run.sh python3 tests/harness/firstdiff.py tests/scripts/m0c/smoke-city.mps \
  --a 'build/ref-gcc-O0/refsim -H ref/micropolis-activity -T ref/patches/headless/headless.tcl' \
  --b 'build/runner/O0/portsim -H ref/micropolis-activity'
```

It names the first frame, every value that differs there, and the first UI
call that does.

## Known difference

`start generate 2` and `start generate 3`. The original starts the city at
the level asked for: `UISetGameLevel` keeps it in Tcl's `GameLevel`
(`micropolis.tcl:5134`), and `UIGenerateNewCity` passes it on. The
reference's `headless.tcl` has no `UISetGameLevel`, so it starts both at
level 1. The port does what the original does. No golden script uses these
levels. The reference gets its fix in a reference PR.
