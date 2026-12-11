# spike/armrefsim: the Norcroft-built reference in the ARMulator

This builds the whole headless reference (`refsim`) with the 3DO compiler
and runs it on an emulated ARM60 in big-endian mode. It then checks that
its per-frame trace and UI call log are identical to the gcc reference.
It turns the M0a "compiles under Norcroft" result into a measured one.
Results are in `docs/M0A_ARMULATOR.md`.

```sh
container/run.sh make -C spike/armrefsim            # build/armrefsim/refsim.aif
container/run.sh make -C spike/armrefsim rt-test    # runtime vs glibc
container/run.sh spike/armrefsim/compare.sh         # 16 cases x 30,000 frames
container/run.sh env FRAMES=200 spike/armrefsim/compare.sh   # quick check
```

Nothing here is part of `core/` or the 3DO build. It's a test rig.

## What is built

The same source files as `ref/build/Makefile`, unmodified:

- the pinned sim sources (upstream's `SRCS` list);
- the bundled Tcl 6.4;
- the reviewed headless layer, from `ref/patches/headless/`.

The compiler is Norcroft ARM C 4.91 build 130, with the devkit's release
flags (`-O2 ... -fpu none -arch 3 -apcs 3/32/nofp/swst/wide/softfp`) and
upstream's `-DIS_LINUX -DNO_AIRCRASH`. Floating point goes through
`platform/softfp`. The image is linked as AIF and run with `armsd -Big
-PRocessor ARM60 -Exec`.

## Build-level seams

These are the gcc build's seams (`ref/patches/README.md`), done in
Norcroft's terms, plus one Norcroft-only change.

| gcc reference | Here | Notes |
| --- | --- | --- |
| `-Dmain=upstream_main` on `sim.c` | The same | |
| `objcopy` renames `rand.c`'s `static next` to a global `ref_rand_next` | `-Dstatic= -Dnext=ref_rand_next` on `rand.c` | armlink can't rename symbols. `static` appears once in `rand.c`. Checked: `rand.o` exports only `ref_rand_next`, `sim_rand` and `sim_srand`, and its code is word-for-word identical to a plain compile. |
| `objcopy` renames `Tcl_Eval` to `TclRealEval` inside Tcl | `-DTcl_Eval=TclRealEval` on the Tcl files | Same effect: the definition and Tcl's own calls are renamed, so only the game's calls reach the logging `Tcl_Eval`. |
| `--wrap=RandomlySeedRand` | `-DRandomlySeedRand=__wrap_RandomlySeedRand` on every sim file except `s_sim.c`, which defines it | `--wrap` redirects only references from other objects. The callers are `s_gen.c` and `s_init.c`. |
| `--wrap=gettimeofday` | The runtime's `gettimeofday` calls `__wrap_gettimeofday` | |
| (none) | `rt/bug001_pad.o` is linked straight after `s_eval.o` | Rig only. BUG-001's `ProblemVotes[10]++` hits `ProblemOrder[0]` (dead) in gcc's layout, but `LastMessage` in Norcroft's. The pad takes the write as `ProblemOrder[0]` does. The link checks that the pad is at `ProblemVotes + 20`. See `docs/M0A_ARMULATOR.md`. |
| (none) | `w_tk.c` is compiled from a copy with `StartMicropolisTimer(NULL)` changed to `StartMicropolisTimer()` | Norcroft only. `w_tk.c:665` passes an argument to a function defined above it with none. gcc accepts that; Norcroft rejects it ("wrong number of parameters"). The function reads no argument. The Makefile checks that the copy differs in exactly one line. `-pcc` mode accepts the call too, but it rejects the POSIX prototypes and changes the dialect, so it isn't used. |

## Headers

Norcroft uses its own built-in headers for the ANSI names (`<stdio.h>`,
`<signal.h>` and the rest) and ignores `-I` for them. Everything else
comes from:

- **`posix/`**: the POSIX headers the sources include. They declare only
  what the sources name, with Linux's values. Two things in them are
  worth knowing:
  - `sys/types.h` renumbers the signals with Linux's numbers, because
    Norcroft's `<signal.h>` numbers its ANSI signals 1-9 and Tcl's
    signal-name `switch` then has duplicate cases. No signal is ever
    delivered.
  - `fcntl.h` maps `errno` to a plain `int` (`__rt_errno`), because
    `tclunix.h` declares `extern int errno`, which Norcroft rejects
    against its own `volatile int __errno`. It also uses Linux's `EDOM`
    and `ERANGE`, which Norcroft numbers 1 and 2. The runtime keeps both
    variables equal.
  - `stdint.h` and `pthread.h` hold types only. The image's `Xlibint.h`
    and `Xthreads.h` need them.
- **The image's X11 headers** (`/usr/include/X11`, from Debian's libx11-dev
  and libxpm-dev), through a directory holding only a symlink to them. The
  gcc reference uses the same headers, so structure layouts match its
  build. They're used at build time only and aren't copied into the repo.
- **Upstream's own headers**, `src/tk`, `src/tcl` and `src/tclx`, as for
  the gcc build. The probe's shims in `spike/norcroft/shim/` aren't used
  here; they fake Tk's types, which is fine for compiling but not for
  running.

## The runtime (`rt/`)

The devkit's `clib.lib` targets Portfolio, so it can't run in the
ARMulator. `rt/` is a small freestanding C library instead.

The rule: **what the headless runs reach is implemented to give glibc's
results. What they don't reach stops the run** with `rt: unsupported
runtime call: NAME` and exit status 3. So a gap shows up as a failed run,
never as a silent difference.

| File | What it does |
| --- | --- |
| `rt_arm.s` | Entry. It reads the command line and the top of memory (`SWI_GetEnv`) and calls `rt_entry`. It has the Demon semihosting SWI wrappers, and the integer division helpers Norcroft calls (`__rt_sdiv`, `__rt_udiv`, the `10` forms and `__rt_divtest`). These truncate toward zero; division by zero stops the run, as x86 traps. |
| `rt_ctype.s` | The C-locale class table Norcroft's `<ctype.h>` macros index, with an entry for `EOF`. It was generated once by a script; the bit meanings are read from the header's macros. |
| `rt_core.c` | `rt_entry` splits the command line, sets up the heap, handles `--rt-stdout=PATH` and calls `main`. Also `exit`, `abort`, `__assert`, `errno`, the environment, `signal` (recorded, never delivered) and the clock. |
| `rt_malloc.c` | An address-ordered free list, first fit, merging neighbours on free, 8-byte aligned. |
| `rt_string.c` | `<string.h>` and `<ctype.h>`, plus `rindex`, `index` and `isascii`. |
| `rt_stdio.c` | Files over semihosting (binary mode, buffered), and the printf family's integer, character, string and pointer conversions. `%e`, `%f`, `%g` and the scanf family stop the run. |
| `rt_stdlib.c` | `strtol`, `strtoul`, `atoi` and `atol` as glibc parses them. `qsort` is a stable merge sort, as glibc 2.36's is when it has memory. `strtod` handles only text with no number, as C does: it converts nothing (Tcl's `expr` tries it on window paths such as `.head0`). A real floating-point number, `system` and the math functions stop the run. |
| `rt_posix.c` | `open`, `read`, `close`, `lseek`, `fstat`, `stat` and `access` over semihosting, for Tcl's `source` and the startup directory checks. Processes, pipes, directories, users and shared memory stop the run. |

**Console and exit status.** stderr goes to the armsd console. stdout goes
there too, unless `--rt-stdout=PATH` names a host file; `compare.sh` uses
that to keep the trace clean. The Demon `SWI_Exit` has no status, so the
runtime prints `rt: exit N` on the console last, and `compare.sh` reads
it.

**`stat` on a directory.** Semihosting has no `stat`. `env_init` checks
that `$SIMHOME` and `$SIMHOME/res/` are directories. armsd opens a
directory without error on a Linux host but can't read it, and that is
how the runtime tells the two apart.

**`rt-test`** builds `rt/test/rttest.c` with gcc against glibc, and with
Norcroft against `rt/`. It runs the second in armsd and requires identical
output. The test covers the integer printf conversions with flags, width
and precision; `strtol`, `strtoul`, `atoi` and `atol` on edge cases and
bases; string compares and searches; every ctype class for `EOF` and
0-255; and `qsort`'s order for equal keys.
