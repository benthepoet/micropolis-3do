#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Two checks of the preview.
# 1. On the PC, the same driver (city.c) on the port's functions and on
#    the original's must give the same city, for every city on the disc,
#    over FRAMES frames. This ties the port to the original over a whole
#    run. It can't check what city.c itself leaves out or does its own way.
# 2. The disc in Opera, with the display task interrupting the city all
#    the time, must reach the state the PC reaches in STOP frames, show
#    that map exactly as tools/m1/render.py draws it, and show the status
#    lines over it properly (tools/m1/statuscheck.py).
# Usage: check.sh ROOT OUT CORE STOP CITIES (platform/preview/Makefile)
set -e
UP=$1 OUT=$2 CORE=$3 STOP=$4 CITIES=$5
FRAMES=8000
VIEW="1600 1200"     # where main.c's first city opens
DATA=$UP/ref/micropolis-activity/cities

for c in $CITIES; do
  port=$("$OUT/pc" "$DATA/$c.cty" $FRAMES 2> "$OUT/pc.log")
  original=$("$OUT/original" "$DATA/$c.cty" $FRAMES 2> "$OUT/original.log")
  echo "$c, $FRAMES frames: original $original, port $port"
  test -n "$port" && test "$port" = "$original"
done

mkdir -p "$OUT/sys"
want=$("$OUT/pc" "$DATA/deadwood.cty" "$STOP" "$OUT/pc.cty" 2> "$OUT/pc.log")
# The city stops by about frame 3,400. C then shows the status lines.
"$UP/build/emu/oprun" --core "$CORE" --system "$OUT/sys" --iso "$OUT/stop$STOP.iso" \
  --frames 5200 --wall-timeout 900 --log "$OUT/check.log" \
  --shot 5000:"$OUT/opera.rgb555" --press 5020:4:c \
  --shot 5200:"$OUT/opera_status.rgb555" > "$OUT/oprun.out" || { tail -5 "$OUT/check.log"; exit 1; }
got=$(sed -n 's/.*preview: checksum \([0-9a-f]*\).*/\1/p' "$OUT/check.log")
echo "deadwood, $STOP frames: PC $want, 3DO $got"
test "$(printf '%8s' "$got" | tr ' ' 0)" = "$want"
# shellcheck disable=SC2086
python3 "$UP/tools/m1/render.py" "$OUT/gen" "$OUT/pc.cty" $VIEW "$OUT/pc_view"
cmp "$OUT/opera.rgb555" "$OUT/pc_view.rgb555"
python3 "$UP/tools/m1/statuscheck.py" "$OUT/opera_status.rgb555" "$OUT/pc_view.rgb555"
echo "preview: OK"
