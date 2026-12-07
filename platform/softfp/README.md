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
| `check_helpers.sh` | Fails if Norcroft-built objects reference a helper `norcroft_abi.o` doesn't export. |
| `test/mutation_test.sh` | Plants three known bugs in `softfp.c`; the PC test must catch each one. |

## Accuracy contract

Every result matches the PC reference's SSE2 scalar arithmetic in its
default mode (gcc 12 `-m32 -msse2 -mfpmath=sse`), bit for bit:
- round to nearest even, gradual underflow, no flush-to-zero;
- conversions to `int` truncate, and out-of-range values or NaN give
  `0x80000000`, as `cvttsd2si` does;
- conversions to `unsigned` copy gcc 12's code sequence exactly, even
  where C leaves the result undefined: NaN and values below 2^31 convert
  as `(unsigned)(int)a` (`-5.0` gives `0xfffffffb`), and values of 2^32
  and above give `0`;
- comparisons follow IEEE, so NaN compares unordered;
- invalid operations (inf - inf, 0 * inf, 0 / 0) give SSE's default NaN
  exactly (`0xFFF8000000000000`, `0xFFC00000`), and both tests check those
  bits.

With a NaN *operand*, the result is that NaN, quieted (the first NaN
operand if both are NaN). Which operand an instruction treats as first is
the compiler's choice, so with NaN inputs the tests only require a NaN.
The simulation never produces a NaN.

## Tests

```sh
container/run.sh make -C platform/softfp test ITERS=3000000     # PC, ~1 min
container/run.sh make -C platform/softfp mutation-test          # planted bugs
container/run.sh make -C platform/softfp arm-test VECTORS=6000  # ARM60 (ARMulator)
container/run.sh make -C platform/softfp check-helpers          # helper set complete
```

Results at the time of writing:
- **PC:** 636,755,428 checks, 0 mismatches.
- **Mutation test:** all three planted bugs caught (tie rounding: 12,481
  mismatches; division sticky bit: 302; -0 < +0: 21).
- **ARM:** 330,000 checks, 0 mismatches, on Norcroft 4.91 build 130 code
  in the ARMulator's ARM60 big-endian model. That covers all 23 helpers
  the M0a probe objects reference, including the reversed `_drdiv`,
  `_drsb`, `_frdiv` and `_frsb`, whose operand order the matching results
  confirm.
- **Helper check:** the 27 probe objects reference 23 helpers; all are
  exported. Run `check_helpers.sh` on the real `core/` objects once they
  exist: a helper that only `core/` uses would otherwise appear only as a
  link error.

## Cost

About 3,200 ARM60 cycles per operation on average in the ARMulator
(division costs the most: it's a 64-step long division). The ARMulator has
no 3DO memory wait states, so treat that as a lower bound. The simulation's
float use is sparse (budget, evaluation, tool drags).
