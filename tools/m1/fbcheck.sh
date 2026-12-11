#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# M1 frame-buffer check (PORT_PLAN, M1 gate): the 3DO build's screen,
# run headless in Opera by tools/emu/oprun, must equal tools/m1/render.py's
# PC render exactly at the 5 check positions, with the status lines
# hidden. A sixth screen, at the last position with the status shown, is
# checked by statuscheck.py: the map outside the status box exactly, and
# inside it only the map or the overlay's own colours.
#
# The M1 program starts on Scenario 1 at (800, 600). C hides the status
# lines; each X press moves to the next check position, in the order
# platform/m1/main.c lists them. Each screen is saved 20 frames after its
# press, long after the double-buffered display has caught up.
#
# Usage: fbcheck.sh OPRUN CORE SYSTEMDIR ISO GENDIR OUTDIR
#   GENDIR  build/m1/gen (tiles.4bpp and tiles.plut, as on the disc)
# OPRUN_OPTS, if set, is passed to oprun (e.g. "--opt opera_bios=panafz1.bin"
# with that file in SYSTEMDIR; no BIOS is needed by default).
# Run it with: container/run.sh make -C platform/m1 fbcheck
set -e
OPRUN=$1 CORE=$2 SYS=$3 ISO=$4 GEN=$5 OUT=$6
HERE=$(dirname "$0")
CITY=$HERE/../../ref/micropolis-activity/res/snro.111
POSITIONS="-16,-16 800,600 333,777 1616,-16 1616,1376"
START=600        # frames until the program is up (it is by about 500)

mkdir -p "$OUT"
args="--press $((START + 20)):3:c"
f=$((START + 40))
for p in $POSITIONS; do
  args="$args --press $f:3:x --shot $((f + 20)):$OUT/opera_$p.rgb555"
  f=$((f + 40))
done
args="$args --press $f:3:c --shot $((f + 20)):$OUT/opera_status.rgb555"
f=$((f + 40))
# shellcheck disable=SC2086
"$OPRUN" --core "$CORE" --system "$SYS" --iso "$ISO" --frames "$f" \
  --log "$OUT/oprun.log" $OPRUN_OPTS $args > "$OUT/oprun.out"

fail=0
for p in $POSITIONS; do
  sx=${p%,*} sy=${p#*,}
  python3 "$HERE/render.py" "$GEN" "$CITY" "$sx" "$sy" "$OUT/pc_$p"
  if cmp -s "$OUT/opera_$p.rgb555" "$OUT/pc_$p.rgb555"; then
    echo "($sx, $sy): identical"
  else
    echo "($sx, $sy): DIFFERENT"
    fail=1
  fi
done
# The last position, now with the status shown.
python3 "$HERE/statuscheck.py" "$OUT/opera_status.rgb555" "$OUT/pc_$p.rgb555" || fail=1
exit $fail
