#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Runs one prototype disc in Opera. Fails unless the simulation ends in
# the reference's state and, part-way through, the map is on screen.
# Usage: run.sh ROOT RATE FAST
set -e
out=$1/build/timeslice/rate$2-$3
"$1/build/emu/oprun" --core /opt/opera/opera_libretro.so \
  --system "$1/build/emu/sys" --iso "$out.iso" --frames 120000 \
  --wall-timeout 1200 --until "timeslice: done" \
  --shot "3000:$out.rgb555" --last-shot "$out-last.rgb555" \
  --log "$out.log" > "$out.oprun"
python3 "$1/spike/timeslice/notblank.py" "$2" "$out.rgb555"
grep -q '^timeslice: MATCH' "$out.log"
