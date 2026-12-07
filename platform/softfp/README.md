# Soft-float for the 3DO build

The ARM60 has no FPU. Norcroft compiled with `-fpu none` turns every
`float`/`double` operation into a call (`_dadd`, `_fmul`, `_dfix` and so
on), but the 3do-devkit has no library providing them. This directory does.

| File | What it is |
| --- | --- |
| `softfp.h`, `softfp.c` | Portable C89 IEEE-754 binary32/binary64 arithmetic using 32-bit words only (no `long long`). Built for both targets. |
| `norcroft_abi.c` | Norcroft's entry points (`_dadd` ... `_fleq`, 36 of them) over `softfp.c`. 3DO only. **Build it with `-apcs .../narrow/...`**: Norcroft passes `float` arguments to these helpers as single registers, and the devkit's usual `/wide` would widen them to `double`. |
| `test/sftest.c` | PC test: every operation against x86 SSE2, bit for bit. |
| `test/kernel.c`, `test/gen_vectors.c`, `test/armtest.c`, `arm/` | ARM test: one expression kernel computed by gcc (expected) and by Norcroft-compiled code running in the ARMulator (actual). |

## Accuracy contract

Every result matches the PC reference's SSE2 scalar arithmetic in its
default mode, bit for bit:
- round to nearest even, gradual underflow, no flush-to-zero;
- integer conversions truncate, and out-of-range values or NaN give
  `0x80000000`, as `cvttsd2si` does;
- comparisons follow IEEE, so NaN compares unordered.

NaN payloads follow SSE's rules (default NaN for invalid operations, and
otherwise the first NaN operand, quieted). Which operand counts as first
depends on the compiler, so payloads are not part of the guarantee. The
simulation never produces a NaN.

## Tests

```sh
container/run.sh make -C platform/softfp test ITERS=3000000     # PC: ~610M checks
container/run.sh make -C platform/softfp arm-test VECTORS=6000  # ARM60: 330k checks
```

Results when added (M0a):
- **PC:** 609,953,027 checks, 0 mismatches. The test was itself checked by
  planting three bugs (tie rounding, the division sticky bit, and the
  signed-zero comparison); each produced mismatches.
- **ARM:** 330,000 checks, 0 mismatches, on Norcroft 4.91 build 130 code
  in the ARMulator's ARM60 big-endian model. That covers all 23 helpers the
  simulation calls, including the reversed `_drdiv`, `_drsb`, `_frdiv` and
  `_frsb`, whose operand order is confirmed by the matching results.

## Cost

About 3,200 ARM60 cycles per operation on average in the ARMulator
(division costs the most: it's a 64-step long division). The ARMulator has
no 3DO memory wait states, so treat that as a lower bound. The simulation's
float use is sparse (budget, evaluation, tool drags).
