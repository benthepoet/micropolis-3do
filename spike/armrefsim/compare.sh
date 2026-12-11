#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# M0a: run the Norcroft-built reference in the ARMulator (ARM60,
# big-endian) against the gcc -O0 reference on the cases of
# ref/build/crosscheck.sh. The per-frame trace and the UI call log
# must be identical, and both runs must exit 0.
#
# Run in the pinned container:
#   container/run.sh spike/armrefsim/compare.sh
# FRAMES (default 30000), JOBS (default: all cores) and CASES (names from
# the list below) can be set in the environment.
set -e
cd "$(dirname "$0")/../.."
FRAMES=${FRAMES:-30000}
JOBS=${JOBS:-$(nproc)}
OUT=build/armrefsim/compare
ALL="s1 s2 s3 s4 s5 s6 s7 s8 l_haight l_kobe l_radial l_linecity g1 g42 g1234 g99999"
# Test scripts: x_<name> for each tests/scripts/**/<name>.mps.
for mps in $(find tests/scripts -name '*.mps' | sort); do
  ALL="$ALL x_$(basename "$mps" .mps)"
done
CASES=${CASES:-$ALL}

# One case: both builds, same arguments as crosscheck.sh.
run_case() {
  name=$1
  case "$name" in
    s*) args="-s ${name#s}" ;;
    l_*) args="-l ref/micropolis-activity/cities/${name#l_}.cty" ;;
    g*) args="-g -S ${name#g}" ;;
  esac
  common="-H ref/micropolis-activity -T ref/patches/headless/headless.tcl -S 7 $args -f $FRAMES"
  case "$name" in
    x_*) mps=$(find tests/scripts -name "${name#x_}.mps" | head -1)
         common="-H ref/micropolis-activity -T ref/patches/headless/headless.tcl -r $mps" ;;
  esac
  # -g cases give -S twice; the later one wins, as in crosscheck.sh.
  set +e
  build/ref-gcc-O0/refsim $common -c "$OUT/$name.gcc.calls" \
    > "$OUT/$name.gcc.trace" 2> "$OUT/$name.gcc.stderr"
  echo $? > "$OUT/$name.gcc.status"
  armsd -Big -PRocessor ARM60 -Exec build/armrefsim/refsim.aif \
    --rt-stdout="$OUT/$name.arm.trace" $common -c "$OUT/$name.arm.calls" \
    > "$OUT/$name.arm.console" 2>&1
  set -e
}

if [ "$1" = "--one" ]; then
  run_case "$2"
  exit 0
fi

make -s -C ref/build
make -s -C spike/armrefsim 2>&1 | grep -v 'apcs /wide is less efficient' || true
rm -rf "$OUT"
mkdir -p "$OUT"

start=$(date +%s)
echo $CASES | tr ' ' '\n' | xargs -P "$JOBS" -I{} "$0" --one {}
end=$(date +%s)

fail=0
for name in $CASES; do
  status=ok
  gst=$(cat "$OUT/$name.gcc.status")
  ast=$(sed -n 's/^rt: exit //p' "$OUT/$name.arm.console")
  if [ "$gst" != 0 ]; then status="gcc exit $gst"; fi
  if [ "$ast" != 0 ]; then
    status="arm exit '${ast:-none}': $(grep '^rt:' "$OUT/$name.arm.console" | head -1)"
  fi
  if [ "$status" = ok ] && ! cmp -s "$OUT/$name.gcc.trace" "$OUT/$name.arm.trace"; then
    first=$(diff "$OUT/$name.gcc.trace" "$OUT/$name.arm.trace" | grep '^[<>]' | head -2 | tr '\n' ' ')
    status="TRACE DIFF: $first"
  fi
  if [ "$status" = ok ] && ! cmp -s "$OUT/$name.gcc.calls" "$OUT/$name.arm.calls"; then
    status="CALL LOG DIFF at line $(cmp "$OUT/$name.gcc.calls" "$OUT/$name.arm.calls" | sed 's/.*line //')"
  fi
  [ "$status" = ok ] || fail=1
  last=$(grep -v '^#' "$OUT/$name.gcc.trace" | tail -1)
  stop=$(grep -c 'stopped' "$OUT/$name.gcc.trace" || true)
  echo "$name: $status  frames=$(grep -vc '^#' "$OUT/$name.gcc.trace") calls=$(wc -l < "$OUT/$name.gcc.calls") last=[$last]$( [ "$stop" = 1 ] && echo ' (paused on UI)')"
done
echo "elapsed $((end - start)) s, FRAMES=$FRAMES"
[ $fail = 0 ] && echo "ALL IDENTICAL (Norcroft/ARMulator vs gcc -O0)" || { echo "MISMATCH"; exit 1; }
