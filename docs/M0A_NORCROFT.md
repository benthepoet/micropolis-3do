# M0a: the original sim core under Norcroft

Can the 3DO compiler build the original simulation code, and what does it
take? This branch answers the compile half of the M0a "compiler changes"
check. The run half (the core running a large city on the FZ-1 with its
frame time on screen) needs a Portfolio wrapper and comes on its own branch.

## Toolchain

| Item | Value |
| --- | --- |
| Devkit | trapexit/3do-devkit at `e997dc336ec7173126203c7107af02ed0577cc4f`, in the container image only (`/opt/3do-devkit`) |
| Image tag | `micropolis-3do-build:ref-71419f5-dk-e997dc3`: the upstream reference commit plus the devkit commit |
| Compiler | Norcroft ARM C vsn 4.91 (ARM Ltd SDT2.51) **build 130**, native Linux i386 |
| Flags | The devkit's release flags: `-O2 -zpno_check_stack -bigend -za1 -zi4 -fpu none -arch 3 -apcs 3/32/nofp/swst/wide/softfp` |
| Defines | Upstream's `-DIS_LINUX -DNO_AIRCRASH`, the same as the reference |

### Which Norcroft build

The devkit ships two builds of the same compiler version:
- Linux build 130 runs natively in the container.
- Windows build 128 (`armcc.exe` with `armcc.dll`) needs Microsoft's
  `MFC42.DLL`, which Wine does not include.

**Decided by the owner (PR #3): native Linux build 130 is the pinned 3DO
compiler, and Wine is not used.** Builds 128 and 130 have not been
compared. The FZ-1 Tier 3 run is the check on real hardware. A reference
PR updates the "Wine with Norcroft" wording in `CLAUDE.md` and
`PORT_PLAN.md`.

## Result: provisionally green (compiles; not yet run)

All 27 files that FUNCTION_MAP is likely to put in core or split compile
with **no source changes**:
- `s_*.c` (12)
- `g_ani.c`
- `rand.c` and `random.c`
- `w_sprite.c`, `w_tool.c`, `w_update.c`, `w_util.c`, `w_budget.c`,
  `w_eval.c`, `w_stubs.c`, `w_con.c`, `w_keys.c`, `w_resrc.c`,
  `w_sound.c` and `w_graph.c`

Reproduce with `container/run.sh spike/norcroft/probe.sh`.

| What compiling took | Count |
| --- | --- |
| Functions restructured | **0** |
| Source lines changed | **0** |
| Header and type shims | 23 files in `spike/norcroft/shim/`, for the POSIX, X11, XShm, Xpm, Tcl and Tk headers `sim.h` includes. The 3DO has none of them. |

Norcroft 4.91 accepts what gcc needed `gnu89` for (`//` comments), plus
K&R definitions and implicit `int`. Each error it raised was a missing
declaration:
- a missing type: `u_int`, `struct stat`, X/Tk structs;
- a pointer-returning function called with no declaration (`ckalloc`, which
  upstream `tcl.h` maps to `malloc`, and `Tk_PathName`, a macro). gcc
  only warns about the implicit int-to-pointer conversion; Norcroft
  rejects it.
- `strerror`, which `s_fileio.c` calls without including `<string.h>`.
  glibc's headers include it indirectly; Norcroft's don't.

By the M0a criteria the compile side is green: only mechanical header and
type shims, 0% of functions restructured. The criteria also require that
"no expression changes meaning", and compiling can't prove that. So the
grade stays **provisional** until the Norcroft build runs against the
reference ("Recommended next steps"). The static checks below cover what
reading can.

## Static checks of meaning

**Standard headers.** Norcroft uses its own built-in ANSI headers for
`<stdio.h>`, `<math.h>`, `<errno.h>` and the rest. It ignores `-I` for
those names; `-J` would replace the path. The devkit's production builds
use only `-I`, so they get Norcroft's C library headers, and Portfolio's
headers only for Portfolio names. Portfolio itself has no `math.h`. The
shared math implementation in the plan is required, not optional.

**Implicit declarations.** The sources call 285 different functions with
no prototype in scope. Cross-checked with ctags against the definitions:
- Non-`int` return types: 7. Five are `void`, and none of their callers
  uses a result. `TickCount` returns a 32-bit `long`, the same as `int`.
  `short tally()` is called from `w_sprite.c` and returns small tile
  categories.
- Parameters affected by default promotion, among calls made from the 27
  probed files: no `float` parameters. (`drawMonth` in `w_graph.c` takes a
  `float`, but it is defined before its calls, so they are prototyped.)
  `SetDemand(double, double, double)` is called with doubles. Within the
  probed files, nine functions take `short` parameters and are called
  unprototyped:
  `ConnecTile`, `DoSPZone`, `MoveMapSim`, `RepairZone`, `SendMesAt`,
  `bulldozer_tool`, `setWandState`, `tally` and `GetIndString`. That is
  only safe while every argument fits in 16 bits. Every call site seen
  passes coordinates, tile numbers, flags or message numbers, but the
  port will add prototypes, so the function-level comparison must test
  these with out-of-range values. This is listed under "Carried to M0b"
  below.

**Falling off the end of non-void functions.** Norcroft flags 249
functions that can return without a value. Only two have callers that
might use the result:
- `ToolDrag`'s result goes to `ToolUp`, whose only caller
  (`EditorCmdToolUp`) ignores it.
- `getDensityStr` is called only with categories 0-4, and every one of
  those cases returns.
So no garbage return value reaches the simulation.

**Evaluation order.** No line has two RNG calls in one expression. The
search matched only `s_sim.c:1233`, and only because `SeedRand(` contains
`Rand(`: that line makes one `sim_rand()` call, plus the clock reads the
seed seam replaces. This line-by-line check misses multi-line expressions;
the M0b inventory covers those.

**Other warnings.** Every warning class in the logs is accounted for:

| Warning | Count | Effect |
| --- | --- | --- |
| Inventing `extern int` / implicit return type / deprecated K&R declaration | 372 / 281 / 276 | The original's K&R style. The checks above show the semantic cases. |
| Implicit or non-value return in a non-void function | 198 + 51 | Checked above: no result reaches the simulation. |
| Variable or static declared but not used; unused label | 31 | None. |
| `apcs /wide` is less efficient | 27 | Flag note from the devkit's flags. |
| Assignment used as a condition | 13 | None. `if (x = ...)` has one fixed meaning in C, so this is a style warning, not a compiler difference. |
| `long` argument for a `%d` format | 11 | None. `long` and `int` are both 32 bits on x86 `-m32` and on ARM. |
| Dangling `else` | 1 | None. C binds it to the nearest `if` on every compiler. |

**`char`.** ARM `char` is unsigned. The only numeric plain-`char` data in
these files is `PowerStackX`/`PowerStackY` (`s_power.c:69`), which hold
coordinates below 128, so signedness can't change them. Every other plain
`char` array is a string buffer.

**Also seen.** `ToolDrag` (`w_tool.c:1668-1675`) interpolates drag paths
with floating-point stepping. The M5 gate (controller input gives the same
tool calls as a mouse drag) depends on reproducing that float math exactly.

## Size (Norcroft, `-O2`)

All 27 objects together:

| Area | Bytes |
| --- | --- |
| Code, literals and constant data | 94,768 |
| Initialised data | 6,384 |
| Zero-initialised data | 11,832 |
| Heap from `initMapArrays` (map, overlays, histories, power map) | 51,320 |

That's about 165 KB before the stack, the C library and the Portfolio
runtime. The M0a memory line is 512 KB for simulation code, data and
stack, so it's **green** with a wide margin. The total includes UI-heavy
files the port won't carry (`w_graph.c`, much of `w_tool.c` and
`w_sprite.c`).

## Owner decision (made)

**Native Linux build 130 as the pinned compiler, without Wine: chosen.**
- *For:* it runs natively in the image, and it's the same compiler version
  as the Windows build. Tier 3 on the FZ-1 checks the real hardware
  anyway.
- *Against:* the plan named Wine. Builds 128 and 130 haven't been compared.
  Comparing them needs Microsoft's `MFC42.DLL` (`winetricks mfc42`) in the
  image, or a one-off compile on a Windows machine.

A reference PR updates `CLAUDE.md` and `PORT_PLAN.md` (including M0c's
"ISO build (Norcroft under Wine)") to name the compiler actually used.

## Carried to M0b

- **FUNCTION_MAP:** the 27 files probed here are a superset of the likely
  core and split files. `w_graph.c`, `w_keys.c` and `w_con.c` may turn
  out display-only, which makes the size figures above conservative.
- **Function-level harness:** test every function the reference calls
  unprototyped with `short` parameters, using arguments outside 16 bits.
  The port will add prototypes and the reference doesn't. Build that list
  from the full call graph of `src/sim`, not from this spike, which saw
  only calls made from the 27 probed files. Round 2 of the review on #3
  found more callers in UI files: `DoTool` (`w_editor.c:290`),
  `doKeyDown`/`doKeyUp` (`w_editor.c:450`), `DoSetMapState`
  (`w_map.c:141`) and `LoadScenario` (`w_sim.c`).
- **Evaluation-order inventory:** look for multi-line expressions with more
  than one side-effecting call.

## Recommended next steps

1. **Run the Norcroft build against the reference on the PC.** The devkit
   includes `armsd`, ARM's debugger with the ARMulator, which models the
   ARM60 big-endian (`armsd -Big -PRocessor ARM60 -Exec`). Linking the
   Norcroft-built original with the headless layer and a small freestanding
   runtime (allocator, `sprintf`, semihosted output) would compare
   Norcroft's traces with the gcc reference frame by frame. That would turn
   "green, pending a run" into a measured result. The same rig could later
   run the port's core on every PR, without the Opera core.
2. **`m0a/fz1-speed`:** a Portfolio program that loads a large city from
   disc, runs the original core at full speed and shows the worst frame
   time. It's for the owner's FZ-1.
