#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Two checks of the preview.
# 1. On the PC, the same driver (city.c) on the port's functions and on
#    the original's must give the same city, for every city on the disc,
#    over FRAMES frames. This ties the port to the original over a whole
#    run. It can't check what city.c itself leaves out or does its own way.
# 2. The disc in Opera, with the display task interrupting the city all
#    the time, must reach the state the PC reaches in STOP frames, show
#    that map exactly as tools/m1/render.py draws it, with the tiles as the
#    map has them and as the display's own clock does, get the PC's number
#    for what all tiles show at every frame (animsum.h), and show the status
#    lines over it properly (tools/m1/statuscheck.py). X then moves the view
#    to the first sprite, which must be drawn as render.py draws it. A then
#    shows one sprite of every type, one half off the screen; so must those.
# Usage: check.sh ROOT OUT CORE STOP CITIES SX=n SY=n (platform/preview/Makefile)
set -e
UP=$1 OUT=$2 CORE=$3 STOP=$4 CITIES=$5
FRAMES=8000
VIEW="${6#SX=} ${7#SY=}"
DATA=$UP/ref/micropolis-activity/cities

for c in $CITIES; do
  port=$("$OUT/pc" "$DATA/$c.cty" $FRAMES 2> "$OUT/pc.log")
  original=$("$OUT/original" "$DATA/$c.cty" $FRAMES 2> "$OUT/original.log")
  echo "$c, $FRAMES frames: original $original, port $port"
  test -n "$port" && test "$port" = "$original"
done

mkdir -p "$OUT/sys"
pc=$("$OUT/pc" "$DATA/deadwood.cty" "$STOP" "$OUT/pc.cty" "$OUT/pc_anim.cty" 2> "$OUT/pc.log")
want=${pc%%[!0-9a-f]*} wantshown=${pc##*[!0-9a-f]}
test -s "$OUT/pc.cty.sprites" || { echo "no sprite at frame $STOP: the check proves nothing"; exit 1; }
# The city stops by about frame 3,400. B then animates the tiles on the
# display's own clock, held at one frame, and C shows the status lines.
# C hides them again and X moves the view to the first sprite. A shows
# one sprite of every type there.
"$UP/build/emu/oprun" --core "$CORE" --system "$OUT/sys" --iso "$OUT/stop$STOP.iso" \
  --frames 5700 --wall-timeout 900 --log "$OUT/check.log" \
  --shot 5000:"$OUT/opera.rgb555" --press 5020:4:b \
  --shot 5100:"$OUT/opera_anim.rgb555" --press 5120:4:c --shot 5300:"$OUT/opera_status.rgb555" \
  --press 5320:4:c --press 5340:4:x --shot 5500:"$OUT/opera_sprite.rgb555" \
  --press 5520:4:a --shot 5700:"$OUT/opera_types.rgb555" > "$OUT/oprun.out" || { tail -5 "$OUT/check.log"; exit 1; }
got=$(sed -n 's/.*preview: checksum \([0-9a-f]*\).*/\1/p' "$OUT/check.log")
echo "deadwood, $STOP frames: PC $want, 3DO $got"
test "$(printf '%8s' "$got" | tr ' ' 0)" = "$want"
shown=$(sed -n 's/.*preview: shown \([0-9a-f]*\).*/\1/p' "$OUT/check.log")
echo "all tiles at every frame: PC $wantshown, 3DO $shown"
test "$(printf '%8s' "$shown" | tr ' ' 0)" = "$wantshown"
# shellcheck disable=SC2086
python3 "$UP/tools/m1/render.py" "$OUT/gen" "$OUT/pc.cty" $VIEW "$OUT/pc_view" "$OUT/pc.cty.sprites"
cmp "$OUT/opera.rgb555" "$OUT/pc_view.rgb555"
# shellcheck disable=SC2086
python3 "$UP/tools/m1/render.py" "$OUT/gen" "$OUT/pc_anim.cty" $VIEW "$OUT/pc_anim" "$OUT/pc.cty.sprites"
if cmp -s "$OUT/pc_anim.rgb555" "$OUT/pc_view.rgb555"; then
  echo "the held frame is the map's own: the check proves nothing"; exit 1
fi
cmp "$OUT/opera_anim.rgb555" "$OUT/pc_anim.rgb555"
python3 "$UP/tools/m1/statuscheck.py" "$OUT/opera_status.rgb555" "$OUT/pc_anim.rgb555"
view=$(sed -n 's/.*preview: view \(-*[0-9]*\) \(-*[0-9]*\).*/\1 \2/p' "$OUT/check.log" | head -n 1)
test -n "$view" || { echo "X moved the view nowhere"; exit 1; }
echo "sprites at frame $STOP: $(tr '\n' ';' < "$OUT/pc.cty.sprites"), view $view"
# shellcheck disable=SC2086
python3 "$UP/tools/m1/render.py" "$OUT/gen" "$OUT/pc_anim.cty" $view "$OUT/pc_sprite" "$OUT/pc.cty.sprites"
# shellcheck disable=SC2086
python3 "$UP/tools/m1/render.py" "$OUT/gen" "$OUT/pc_anim.cty" $view "$OUT/pc_nosprite"
if cmp -s "$OUT/pc_sprite.rgb555" "$OUT/pc_nosprite.rgb555"; then
  echo "no sprite in the view: the check proves nothing"; exit 1
fi
cmp "$OUT/opera_sprite.rgb555" "$OUT/pc_sprite.rgb555"
# Each line gives type * 100 + frame, x and y.
sed -n 's/.*preview: sprite \([0-9]*\) \(-*[0-9]*\) \(-*[0-9]*\).*/\1 \2 \3/p' "$OUT/check.log" |
  while read -r tf x y; do echo "$((tf / 100)) $((tf % 100)) $x $y"; done > "$OUT/types.sprites"
test "$(cut -d' ' -f1 "$OUT/types.sprites" | sort -u | wc -l)" -eq 8 || { echo "not every sprite type shown"; exit 1; }
# shellcheck disable=SC2086
python3 "$UP/tools/m1/render.py" "$OUT/gen" "$OUT/pc_anim.cty" $view "$OUT/pc_types" "$OUT/types.sprites"
cmp "$OUT/opera_types.rgb555" "$OUT/pc_types.rgb555"
echo "every sprite type: as render.py draws them"
echo "preview: OK"
