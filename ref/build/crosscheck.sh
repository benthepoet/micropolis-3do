#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# M0a reference gate: build gcc/clang x -O0/-O2, run a set of start
# conditions on each, and require identical per-frame traces, and
# identical traces on a repeated run of the gcc -O0 reference.
# Run inside the pinned container: container/run.sh ref/build/crosscheck.sh
set -e
cd "$(dirname "$0")/../.."
FRAMES=${FRAMES:-30000}
OUT=build/crosscheck
rm -rf "$OUT"; mkdir -p "$OUT"

BUILDS="gcc:-O0 gcc:-O2 clang:-O0 clang:-O2"
for b in $BUILDS; do
  make -s -C ref/build CC="${b%%:*}" OPT="${b#*:}"
done

CASES="s1:-s_1 s2:-s_2 s3:-s_3 s4:-s_4 s5:-s_5 s6:-s_6 s7:-s_7 s8:-s_8"
for c in haight kobe radial linecity; do
  CASES="$CASES l_$c:-l_ref/micropolis-activity/cities/$c.cty"
done
for seed in 1 42 1234 99999; do
  CASES="$CASES g$seed:-g_-S_$seed"
done

fail=0
for case in $CASES; do
  name=${case%%:*}
  args=$(echo "${case#*:}" | tr _ ' ')
  # -l keeps its path's underscores: rebuild it if needed
  case "$name" in l_*) args="-l ref/micropolis-activity/cities/${name#l_}.cty";; esac
  for b in $BUILDS; do
    tag="$(echo $b | tr -d :-)"
    build/ref-${b%%:*}${b#*:}/refsim -H ref/micropolis-activity \
      -T ref/patches/headless/headless.tcl -S 7 $args -f "$FRAMES" \
      -c "$OUT/$name.$tag.calls" > "$OUT/$name.$tag.trace"
  done
  build/ref-gcc-O0/refsim -H ref/micropolis-activity \
    -T ref/patches/headless/headless.tcl -S 7 $args -f "$FRAMES" \
    > "$OUT/$name.repeat.trace"
  ref="$OUT/$name.gccO0.trace"
  status=ok
  for f in "$OUT/$name".*.trace; do
    cmp -s "$ref" "$f" || { status="DIFF $(basename $f)"; fail=1; }
  done
  last=$(grep -v '^#' "$ref" | tail -1)
  stop=$(grep -c 'stopped' "$ref" || true)
  echo "$name: $status  frames=$(grep -vc '^#' "$ref") last=[$last]$( [ "$stop" = 1 ] && echo ' (paused on UI)')"
done
[ $fail = 0 ] && echo "ALL IDENTICAL" || { echo "MISMATCH"; exit 1; }
