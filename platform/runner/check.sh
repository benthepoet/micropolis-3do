#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Tier 1, every PR: the port runs every test script and its results equal
# the golden traces (docs/SCRIPT_FORMAT.md, section 5). Only the line that
# names the runner may differ.
#   container/run.sh make -C platform/runner check
set -e
cd "$(dirname "$0")/../.."
fail=0
for level in "$@"; do
  sim=build/runner/$level/portsim
  n=0
  for mps in $(find tests/scripts -name "*.mps" | LC_ALL=C sort); do
    rel=${mps#tests/scripts/}
    rel=${rel%.mps}
    out=build/runner/$level/results/$rel.result
    mkdir -p "$(dirname "$out")"
    n=$((n + 1))
    if ! $sim -H ref/micropolis-activity -r "$mps" > "$out"; then
      echo "runner: $level $rel: the runner failed"
      fail=1
      continue
    fi
    grep -v "^# runner " "$out" > "$out.a"
    grep -v "^# runner " "tests/golden/$rel.result" > "$out.b"
    if ! cmp -s "$out.a" "$out.b"; then
      echo "runner: $level $rel: differs from the golden trace:"
      diff "$out.b" "$out.a" | head -4
      fail=1
    fi
  done
  [ $n -gt 0 ] || { echo "runner: no scripts"; exit 1; }
  [ $fail = 0 ] && echo "runner: $level: $n scripts equal the golden traces"
done
[ $fail = 0 ] || {
  echo "runner: find the first difference with tests/harness/firstdiff.py"
  exit 1
}
