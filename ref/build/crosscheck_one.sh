#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# One start condition or one test script for crosscheck.sh, which sets
# OUT, FRAMES and BUILDS: run it on every build and again on gcc -O0, and
# compare. Prints one line; a difference also leaves OUT/<name>.bad.
#   crosscheck_one.sh case <name>:<arguments, _ for a space>
#   crosscheck_one.sh script <file.mps>
set -e
HL="-H ref/micropolis-activity -T ref/patches/headless/headless.tcl"
if [ "$1" = case ]; then
  name=${2%%:*}
  args=$(echo "${2#*:}" | tr _ ' ')
  # -l keeps its path's underscores: rebuild it if needed
  case "$name" in l_*) args="-l ref/micropolis-activity/cities/${name#l_}.cty";; esac
  args="-S 7 $args -f $FRAMES"
else
  name=x_$(basename "$2" .mps)
  args="-r $2"
fi
# Until every step has passed, it has not.
: > "$OUT/$name.bad"
for b in $BUILDS; do
  tag="$(echo $b | tr -d :-)"
  build/ref-${b%%:*}${b#*:}/refsim $HL $args \
    -c "$OUT/$name.$tag.calls" > "$OUT/$name.$tag.trace"
done
build/ref-gcc-O0/refsim $HL $args > "$OUT/$name.repeat.trace"
ref="$OUT/$name.gccO0.trace"
status=ok
for f in "$OUT/$name".*.trace; do
  cmp -s "$ref" "$f" || status="DIFF $(basename $f)"
done
if [ "$1" = script ]; then
  for f in "$OUT/$name".*.calls; do
    cmp -s "$OUT/$name.gccO0.calls" "$f" || status="CALL LOG DIFF $(basename $f)"
  done
  echo "$name: $status  $(grep '^E ' "$ref")"
else
  last=$(grep -v '^#' "$ref" | tail -1)
  stop=$(grep -c 'stopped' "$ref" || true)
  echo "$name: $status  frames=$(grep -vc '^#' "$ref") last=[$last]$( [ "$stop" = 1 ] && echo ' (paused on UI)')"
fi
[ "$status" != ok ] || rm "$OUT/$name.bad"
