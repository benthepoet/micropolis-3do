# M0a: soft-float for the 3DO build

## Finding

The 3do-devkit cannot link C code that uses `float` or `double`.
- Norcroft with `-fpu none` (the devkit's flags) compiles each float
  operation into a call to `_dadd`, `_dmul`, `_dfix` and the rest. Nothing
  in the devkit or in the Portfolio libraries defines them. Linking a
  two-line float test against the devkit's full library list leaves them
  all undefined.
- Norcroft's `long long` helpers (`_ll_mul`, `_ll_ushift_r`, ...) are
  missing too.

The original simulation uses floats: the funding percentages
(`roadPercent` and the rest), `LVAverage * .7` in `DoProblems`, `ToolDrag`'s
drag stepping (`w_tool.c:1639-1675`) and the demand valves. So the port
needs its own soft-float, and it has to match the PC reference's SSE2
results bit for bit.

## Decision

The owner chose our own C89 library over Berkeley SoftFloat 3e, which
would need `long long` helpers written in ARM assembly, and over removing
floats from the core. It lives in `platform/softfp/`; see its README.

**Licensing.** `softfp.c` follows SoftFloat Release 2 closely, so it is
treated as a derivative work (owner's decision on #5). The Release 2c
notice is in its header, and both releases' notices are in
`platform/softfp/SOFTFLOAT-NOTICES`. Release 2's notice asks users to
indemnify the author. Whether that fits GPLv3 is disputed, so it joins the
pre-release legal review in PORT_PLAN. If the answer is no, `softfp.c` is
restructured; the tests here define the behaviour it must keep.

## Result

| Check | Result |
| --- | --- |
| PC, against x86 SSE2 | 636,755,428 checks, 0 mismatches, including exact default-NaN bits and every unsigned conversion. Random bit patterns; nearby exponents (cancellation); short significands (exact ties); subnormals; huge values; integers; every special value against every special value. |
| The PC test itself | `make mutation-test`: three planted bugs (tie rounding, division sticky bit, signed-zero comparison) are each caught. |
| Helper set | `make check-helpers`: the 23 helpers the 27 probe objects reference are all exported. This must be rerun on `core/` objects once they exist. |
| ARM60 (ARMulator), Norcroft-compiled | 330,000 checks, 0 mismatches, on 6,000 vectors of 55 expressions. Exercises all 23 helpers the simulation calls, including the reversed forms, plus the `ToolDrag` and `* .7` shapes. |
| Strict C89 | `softfp.c` and the PC test build with `-std=c89 -pedantic -Wall -Wextra -Werror`. |

## Things the 3DO build must know

- **`/narrow` for the helpers.** Norcroft passes `float` arguments to its
  soft-float helpers as single registers. Built with the devkit's
  `-apcs .../wide/...`, the helpers expect widened `double` arguments, and
  the mismatch corrupts the stack. `norcroft_abi.c` must be built
  `/narrow`; the rest of the code keeps the devkit's flags.
- **The ARMulator runs Norcroft code headlessly.** `armsd -Big -PRocessor
  ARM60 -Exec` runs an AIF image with Demon semihosting for output
  (`platform/softfp/arm/`). This is the base for running the
  Norcroft-built original against the reference (the next M0a step).
- **Cost.** About 3,200 ARM60 cycles per float operation in the
  ARMulator, more on real hardware with wait states. The simulation's
  float use is sparse, but M2's per-phase timing should note it.
