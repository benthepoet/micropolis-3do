# M0a: the Norcroft-built original, run against the reference

`docs/M0A_NORCROFT.md` showed that the original sim compiles under
Norcroft with no source changes. It left the grade provisional, because
compiling can't show that no expression changes meaning. This branch runs
the code. The whole headless reference (the pinned sim, Tcl 6.4 and the
headless layer) is built with Norcroft and the devkit's release flags. It
runs on an emulated ARM60 in big-endian mode, and its traces are compared
with the gcc `-O0` reference frame by frame.

How it's built and what each piece does: `spike/armrefsim/README.md`.

## Result

**Identical to the gcc reference in all 16 cases**, with the BUG-001 pad
described below. The cases are the reference cross-check's: scenarios
1-8, four bundled cities and four generated maps, up to 30,000 frames
each. That's 294,199 frames and 11,826 UI calls, with every frame's state
hash and the whole call log identical.

| Check | Result |
| --- | --- |
| `compare.sh`, 16 cases, `FRAMES=30000` | ALL IDENTICAL. Runs that pause on a UI dialog stop at the same frame as the reference. Image `refsim.aif` sha256 `c2bbc610...e9f4`, 2,083 s on 12 cores. |
| First run, without the pad | 14 of 16 identical. 2 differed only by BUG-001's write (below). |
| `make rt-test` | The runtime matches glibc on 1,022 lines: integer printf, `strtol`/`strtoul`/`atoi`, string functions, ctype, and `qsort` order |
| `rand.c` seam | `rand.o` exports only `ref_rand_next`, `sim_rand` and `sim_srand`, and its code is identical to a plain compile |

This exercises every path the 16 cases reach, and more of the original
than the port will carry. That includes city loading (the byte swapping
in `s_fileio.c` checks endianness at run time and is a no-op on the
big-endian ARM), map generation, the earthquake shake path, Tcl 6.4 and
the soft-float library. Code the cases don't reach isn't tested: budget
and end-of-game dialogs, tools, the floating-point drag code and file
saving.

## What it took

| Item | Count |
| --- | --- |
| Upstream source lines changed | **0** in the sim and Tcl. One argument is dropped at build time in `w_tk.c` (below). |
| Functions restructured | **0** |
| Build-level seams | The gcc reference's four (`main` rename, `rand.c`'s `next`, `Tcl_Eval` rename, seed wrap), in Norcroft's terms; plus the `w_tk.c` copy |
| POSIX headers | 19 small headers in `spike/armrefsim/posix/`. The image's X11 headers and upstream's Tk/Tcl headers are used as they are. |
| Runtime | A freestanding C library in `spike/armrefsim/rt/` (about 1,900 lines including the ctype table), because the devkit's `clib.lib` targets Portfolio |

**The one Norcroft-only change.** `w_tk.c:665` calls
`StartMicropolisTimer(NULL)`, but the function is defined above it in K&R
style with no parameters. gcc accepts the extra argument. Norcroft rejects
it ("wrong number of parameters"). The function reads no argument, so the
build compiles a copy with the `NULL` removed, and checks that exactly one
line differs. This is the "mechanical dialect fix" class in the M0a
compiler criteria. It's in `w_tk.c`, which is Tk glue, not simulation
code. The port's `core/` won't contain it.

**Norcroft dialect points the port must know**, found here and not in the
27-file probe:
- Norcroft rejects a call with the wrong number of arguments when the K&R
  definition is in view. gcc doesn't.
- Its built-in `<signal.h>` and `<errno.h>` can't be replaced with `-I`.
  They number signals and errno values differently from Linux.
- `main(void)` and `main(int, char **)` import different startup symbols
  (`_main`, or `__main` and `_main_arg`).
- `printf`-family calls with no floating-point conversion in a literal
  format call `_printf`, `_sprintf` and `_fprintf`. Structure copies call
  `_memcpy`.
- Division calls `__rt_sdiv`, `__rt_sdiv10` and `__rt_divtest`. The
  Portfolio libraries supply these on the 3DO.

## BUG-001 under Norcroft

`VoteProblems` reads `ProblemTable[10]` and increments `ProblemVotes[10]`
(`docs/BUG_REGISTER.md`). In the gcc reference these are `ProblemTaken[0]`
and `ProblemOrder[0]`. In Norcroft's layout:

| Access | gcc `-O0` reference | Norcroft (this link) |
| --- | --- | --- |
| Read `ProblemTable[10]` | `ProblemTaken[0]` | `ProblemTaken[0]`: the same |
| Write `ProblemVotes[10]++` | `ProblemOrder[0]`, overwritten by `DoProblems` straight away | `LastMessage[0..1]` in `s_msg.o`: the first halfword after `s_eval.o`'s zero-initialised area. Norcroft puts `ProblemOrder` in the initialised data area. |

Big-endian, the write adds 1 to `LastMessage[1]`. `SetMessageField` skips
a message equal to `LastMessage`, so after the write it could resend a
message the reference skips. That would be an extra `UISetMessage` in the
call log. The UBSan reference build shows the write happening within
30,000 frames in 10 of the 16 cases (s1, s2, s6, s7, s8 and all four
cities).

**Observed.** The first full run, without a pad, matched in 14 of the 16
cases. The other two differed in exactly this way:

| Case | First difference | What happened |
| --- | --- | --- |
| `l_haight` | frame 22202 | An extra `UISetMessage {Inadequate rail system.}`, repeating the message sent at frame 16058 |
| `l_radial` | frame 11738, and again at 17978 | Extra `UISetMessage {Residents demand a Stadium.}` (last sent at 7642) and `{Blackouts reported. Check power map.}` (last sent at 16954) |

In both cases, frame, city time and funds stay identical on every frame
to the end. Only the call log, and the trace hash that includes it,
differs.

**Proof that it's the only cause.** The rig links a pad object
(`rt/bug001_pad.c`) straight after `s_eval.o`, so the write lands in a
dead halfword, as it does in the reference. The Makefile checks from the
symbol table that the pad is at `ProblemVotes + 20`. With the pad, both
cases are identical to the reference for their full length, and so is the
full 16-case run below.

None of this changes the port: BUG-001 already requires `core/` to
reproduce the reference's layout explicitly, not to rely on the
compiler's.

## What this rig is for next

- **The port's core on every PR.** The same rig can run `core/` built with
  Norcroft against the reference without the Opera core. That's a Tier 2
  check that tests the compiler, not just the code.
- **Speed.** The ARMulator counts cycles, but with no 3DO memory timing, and
  this build includes Tcl and the headless layer. The M0a speed grade still
  needs the FZ-1 (deferred by the owner on 7 December 2026).

## Grade

**Compiler changes: green, now measured.** The Norcroft-built original
runs identically to the reference. Getting there took no restructured
functions and no changed expressions. The changes were the header shims
and one dropped argument in Tk glue code. BUG-001 isn't a compiler
difference: it's the original's out-of-bounds write, whose target depends
on layout, and the register already requires the port to fix its layout
explicitly.

The speed, memory and boot checks still need the FZ-1.
