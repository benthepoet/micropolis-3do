#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Tier 1, every PR: the port runs every test script and its results equal
# the golden traces (docs/SCRIPT_FORMAT.md, section 5). Only the line that
# names the runner may differ. A script in tests/scripts/PENDING has no
# golden trace yet (tests/harness/golden.sh), and is compared with the
# reference's own result instead.
#   container/run.sh make -C platform/runner check
#   check.sh <level>...
#   check.sh --one <level> <file.mps>
set -e
cd "$(dirname "$0")/../.."
P=tests/scripts/PENDING

if [ "$1" = --one ]; then
  level=$2 rel=${3#tests/scripts/}
  rel=${rel%.mps}
  out=build/runner/$level/results/$rel.result
  mkdir -p "$(dirname "$out")"
  rm -f "$out.ok"
  want=tests/golden/$rel.result
  if [ -f $P ] && grep -Fxq "$rel" $P; then
    want=$out.ref
    build/ref-gcc-O0/refsim -H ref/micropolis-activity \
      -T ref/patches/headless/headless.tcl -r "$3" > "$want" ||
      { echo "runner: $level $rel: the reference failed"; exit 0; }
  fi
  build/runner/$level/portsim -H ref/micropolis-activity -r "$3" > "$out" ||
    { echo "runner: $level $rel: the runner failed"; exit 0; }
  [ -f "$want" ] ||
    { echo "runner: $level $rel: no golden trace, and not in $P"; exit 0; }
  grep -v "^# runner " "$out" > "$out.a"
  grep -v "^# runner " "$want" > "$out.b"
  if grep -q "^E " "$out.b" && cmp -s "$out.a" "$out.b"; then
    touch "$out.ok"
  else
    echo "runner: $level $rel: differs from $want:"
    diff "$out.b" "$out.a" | head -4
  fi
  exit 0
fi

[ $# -gt 0 ] || { echo "runner: no level"; exit 1; }
fail=0
scripts=$(find tests/scripts -name "*.mps" | LC_ALL=C sort)
n=$(echo "$scripts" | grep -c .) || { echo "runner: no scripts"; exit 1; }
waiting=0
[ ! -f $P ] || waiting=$(grep -v "^#" $P | grep -c . || true)
for level in "$@"; do
  rm -rf "build/runner/$level/results"
  echo "$scripts" | xargs -P "$(nproc)" -n 1 sh "$0" --one "$level"
  ok=$(find "build/runner/$level/results" -name "*.ok" | wc -l)
  if [ "$ok" = "$n" ]; then
    echo "runner: $level: $n scripts equal ($waiting with the reference, the rest with the golden traces)"
  else
    echo "runner: $level: $ok of $n scripts equal"; fail=1
  fi
done
[ $fail = 0 ] || {
  echo "runner: find the first difference with tests/harness/firstdiff.py"
  exit 1
}
