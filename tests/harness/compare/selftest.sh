#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The comparison engine's own test. Run in the pinned container:
#   container/run.sh sh tests/harness/compare/selftest.sh
#
# In place of a port it uses the original's random-number functions,
# compiled a second time (clang -O2). They must match. Copies with one
# planted mistake each must not.
set -e
cd "$(dirname "$0")/../../.."
make -s -C ref/build CC=gcc OPT=-O0
S=ref/micropolis-activity/src
W=build/compare/selftest
rm -rf "$W"
mkdir -p "$W"
PIN="-m32 -fno-pie -msse2 -mfpmath=sse -fwrapv -fno-strict-aliasing -ffp-contract=off"
C89="gcc $PIN -std=c89 -pedantic -Wall -Wextra -Werror -Itests/harness/compare"
$C89 -c tests/harness/compare/compare.c -o "$W/compare.o"

# try NAME [SED-EXPRESSION FILE [FUNCTION]]: build and run one "port".
try() {
  d=$W/$1
  mkdir -p "$d/cases"
  cp $S/sim/rand.c "$d/rand.c"
  cp tests/compare/rand.c "$d/cases/rand.c"
  { echo '#include "sim.h"'
    sed -n '/^#define RANDOM_RANGE/,/^RandomlySeedRand/p' $S/sim/s_sim.c |
      sed '$d'
    sed -n '/^SeedRand(int seed)/,/^}/p' $S/sim/s_sim.c
  } > "$d/s_sim.c"
  if [ -n "$2" ]; then
    cp "$d/$3" "$d/before"
    sed -i "$2" "$d/$3"
    ! cmp -s "$d/before" "$d/$3" || { echo "selftest: $1 not planted"; exit 1; }
  fi
  for f in rand s_sim; do
    clang $PIN -O2 -std=gnu89 -DIS_LINUX -DNO_AIRCRASH -w -Wno-return-type \
      -I$S/sim/headers -I$S/tcl -I$S/tclx/src -I$S/tk -c "$d/$f.c" -o "$d/$f.o"
  done
  $C89 -Wno-unused-function -c "$d/cases/rand.c" -o "$d/cases/rand.o"
  python3 tests/harness/compare/build.py build/ref-gcc-O0 "$d/compare" \
    "$d/rand.o" "$d/s_sim.o" -- "$d/cases/rand.o" -- "$W/compare.o" \
    > "$d/log" 2>&1 && "$d/compare" $4 >> "$d/log" 2>&1
}
# caught NAME SED FILE MESSAGE [FUNCTION]: the mistake must fail, with this message.
caught() {
  if try "$1" "$2" "$3" "$5"; then
    echo "selftest: FAIL: $1 not caught"; exit 1
  fi
  grep -q "$4" "$W/$1/log" || {
    echo "selftest: FAIL: $1 failed for another reason:"; cat "$W/$1/log"
    exit 1; }
  echo "caught $1: $(grep -m1 "$4" "$W/$1/log")"
}

try same || { cat "$W/same/log"; exit 1; }
cat "$W/same/log"
caught constant 's/+ 12345/+ 12347/' rand.c 'sim_rand, .*original returns'
caught boundary 's/>= maxMultiple/> maxMultiple/' s_sim.c '^Rand, .*original returns'
caught lost-write 's/^\tnext = seed;/\t;/' rand.c 'rand__next differs'
caught start-value 's/QUAD next = 1;/QUAD next = 2;/' rand.c \
  'initial values.*rand__next differs'
caught size 's/static unsigned QUAD next/static unsigned short next/' rand.c \
  '2 bytes in the port, 4 in the original'
caught new-global '$a int made_up;' rand.c 'the original has no such global'
# The port without the generator's state: it uses a C library variable.
caught no-global 's/^static unsigned QUAD next = 1;/extern int optind;\n#define next (*(unsigned *)\&optind)/' \
  rand.c 'rand__next differs.*no such global' SeedRand
caught new-function '$a int made_up(void) { return 0; }' s_sim.c \
  'the original has no such function'
caught no-case '/"SeedRand", run_SeedRand/d' cases/rand.c \
  'SeedRand: ported, but no case tests it'
caught const-table '$a const int made_up = 1;' rand.c 'const in the port'
caught wrong-case 's/"SeedRand", run_SeedRand/"SeedRand", run_sim_srand/' \
  cases/rand.c 'SeedRand: its case calls the original 0 times'
caught one-sided 's/short b = Rand(/short b = ref_Rand(/' cases/rand.c \
  '^Rand, .*original returns\|Rand: its case calls'
echo "selftest: OK"
