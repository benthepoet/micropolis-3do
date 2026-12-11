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
make -s -C tests/harness test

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
# Test scripts (docs/SCRIPT_FORMAT.md): every tests/scripts/**/*.mps on
# all four builds and again on gcc -O0. Result files and call logs must
# be identical.
dups=$(find tests/scripts -name '*.mps' -exec basename {} \; | sort | uniq -d)
[ -z "$dups" ] || { echo "duplicate script names: $dups"; exit 1; }
for mps in $(find tests/scripts -name '*.mps' | sort); do
  name=x_$(basename "$mps" .mps)
  for b in $BUILDS; do
    tag="$(echo $b | tr -d :-)"
    build/ref-${b%%:*}${b#*:}/refsim -H ref/micropolis-activity \
      -T ref/patches/headless/headless.tcl -r "$mps" \
      -c "$OUT/$name.$tag.calls" > "$OUT/$name.$tag.trace"
  done
  build/ref-gcc-O0/refsim -H ref/micropolis-activity \
    -T ref/patches/headless/headless.tcl -r "$mps" > "$OUT/$name.repeat.trace"
  ref="$OUT/$name.gccO0.trace"
  status=ok
  for f in "$OUT/$name".*.trace; do
    cmp -s "$ref" "$f" || { status="DIFF $(basename $f)"; fail=1; }
  done
  for f in "$OUT/$name".*.calls; do
    cmp -s "$OUT/$name.gccO0.calls" "$f" || { status="CALL LOG DIFF $(basename $f)"; fail=1; }
  done
  echo "$name: $status  $(grep '^E ' "$ref")"
done

# Runtime script errors stop the run with a reason on the E line.
neg() { # name expected-reason-text events...
  n=$1 want=$2; shift 2
  { printf 'micropolis-script 1\nname %s\nstart generate 1\nseed 1\n' "$n"
    printf 'frames 50\npriority 2\nspeed 3\n'
    for o in autobudget autogoto autobulldoze disasters sound animation \
             messages notices; do echo "option $o 1"; done
    for e in "$@"; do echo "$e"; done; } > "$OUT/$n.mps"
  got=$(build/ref-gcc-O0/refsim -H ref/micropolis-activity \
    -T ref/patches/headless/headless.tcl -r "$OUT/$n.mps" | grep '^E ')
  case "$got" in
    *"$want"*) echo "$n: ok  $got" ;;
    *) echo "$n: FAIL  got [$got], want [$want]"; fail=1 ;;
  esac
}
neg neg-outside "outside the editor view" "@1 down 8 8"
neg neg-pause "pause while paused" "@1 pause" "@1 pause"
neg neg-resume "resume while running" "@1 resume"
neg neg-later "event after a pause" "@1 pause" "@2 tax 5"
neg neg-paused "stopped no-pending-events" "@1 pause"

# State dumps (tests/harness/README.md, "Dump tool") are the same on all
# four builds, and their hash line equals the F line's state hash.
for b in $BUILDS; do
  tag="$(echo $b | tr -d :-)"
  build/ref-${b%%:*}${b#*:}/refsim -H ref/micropolis-activity \
    -T ref/patches/headless/headless.tcl -r tests/scripts/m0c/smoke-tools.mps \
    -a -D 150 -O "$OUT/dump.$tag" > "$OUT/dump.$tag.trace"
done
status=ok
for b in $BUILDS; do
  tag="$(echo $b | tr -d :-)"
  cmp -s "$OUT/dump.gccO0" "$OUT/dump.$tag" || { status="DIFF $tag"; fail=1; }
done
want=$(sed -n 's/^F 150 [^ ]* [^ ]* \([^ ]*\) .*/\1/p' "$OUT/dump.gccO0.trace")
[ "$(tail -1 "$OUT/dump.gccO0")" = "# hash $want" ] || { status="hash line not $want"; fail=1; }
echo "dump smoke-tools@150: $status  $(grep -vc '^#' "$OUT/dump.gccO0") values"

[ $fail = 0 ] && echo "ALL IDENTICAL" || { echo "MISMATCH"; exit 1; }
