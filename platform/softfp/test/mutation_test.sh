#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Plant known bugs in softfp.c, one at a time, and require the PC test to
# report mismatches for each. Run from platform/softfp; $1 = build dir.
set -e
out=$1
pcflags="-m32 -msse2 -mfpmath=sse -ffp-contract=off -fwrapv -O0 -std=c89"
status=0
try() {
  desc=$1; pattern=$2; replacement=$3
  python3 -c 'import sys
s=open("softfp.c").read()
if sys.argv[1] not in s: sys.exit("pattern not found")
open(sys.argv[3],"w").write(s.replace(sys.argv[1],sys.argv[2],1))' \
    "$pattern" "$replacement" "$out/mutant.c"
  gcc $pcflags -I. -o "$out/mutant" "$out/mutant.c" test/sftest.c
  if "$out/mutant" 50000 > "$out/mutant.log"; then
    echo "NOT CAUGHT: $desc"; status=1
  else
    echo "caught: $desc ($(tail -1 "$out/mutant.log"))"
  fi
}
try "tie rounding to even removed" \
    "if (round_bits == 0x200) sig.lo &= ~1UL;" "if (0) sig.lo &= ~1UL;"
try "division sticky bit removed" \
    "  if (!iszero64(rem)) q.lo |= 1;" "  if (0) q.lo |= 1;"
try "-0 < +0 made true" \
    "    return as && (((a.hi | b.hi) & 0x7FFFFFFFUL) != 0 || (a.lo | b.lo) != 0);" \
    "    return as;"
exit $status
