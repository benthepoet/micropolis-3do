#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The preview disc in Opera, with the display task interrupting the city
# all the time, must reach the state the PC reaches running the same
# frames, and show that map exactly as tools/m1/render.py draws it.
# Usage: check.sh ROOT OUT CORE STOP (platform/preview/Makefile)
set -e
UP=$1 OUT=$2 CORE=$3 STOP=$4
VIEW="1600 1200"     # where main.c's first city opens

mkdir -p "$OUT/sys"
want=$("$OUT/pc" "$UP/ref/micropolis-activity/cities/deadwood.cty" "$STOP" "$OUT/pc.cty" 2> "$OUT/pc.log")
"$UP/build/emu/oprun" --core "$CORE" --system "$OUT/sys" --iso "$OUT/stop$STOP.iso" \
  --frames 20000 --wall-timeout 900 --log "$OUT/check.log" --until "preview: checksum" \
  --last-shot "$OUT/opera.rgb555" > "$OUT/oprun.out" || { tail -5 "$OUT/check.log"; exit 1; }
got=$(sed -n 's/.*preview: checksum \([0-9a-f]*\).*/\1/p' "$OUT/check.log")
echo "after $STOP frames: PC $want, 3DO $got"
test "$(printf '%8s' "$got" | tr ' ' 0)" = "$want"
# shellcheck disable=SC2086
python3 "$UP/tools/m1/render.py" "$OUT/gen" "$OUT/pc.cty" $VIEW "$OUT/pc_view"
cmp "$OUT/opera.rgb555" "$OUT/pc_view.rgb555"
echo "preview: OK, the same city and the same picture"
