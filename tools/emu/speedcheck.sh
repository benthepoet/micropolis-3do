#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Tier 2 check on the M0a speed-test disc (spike/fz1speed): run menu
# entries headless in Opera and require each run's state lines, the
# "frame citytime funds hash" line every game year and the header and
# stop lines around them, to equal the gcc -O0 PC reference's for the
# same arguments, line for line. This is the reference sim compiled by
# Norcroft for the 3DO, checked whole against the PC build.
#
# Usage: [ENTRIES=label,label] [WALL=seconds] speedcheck.sh OPRUN CORE SYSTEMDIR STDIR REFSIM OUTDIR
#   STDIR   build/fz1speed: the ISO, expected.h and disc/ from its make
#   REFSIM  build/ref-gcc-O0/refsim, the build expected.h was made from
#   ENTRIES menu labels to run, comma-separated, e.g. "Scenario 1,City
#           kobe.cty"; default Scenarios 1-8
#   WALL    real-time limit for each run, in seconds; default 1200
# Run it with: container/run.sh make -C tools/emu speedcheck
set -e
OPRUN=$1 CORE=$2 SYS=$3 ST=$4 REFSIM=$5 OUT=$6
ENTRIES=${ENTRIES:-Scenario 1,Scenario 2,Scenario 3,Scenario 4,Scenario 5,Scenario 6,Scenario 7,Scenario 8}
ISO=$(ls "$ST"/*.iso)
FRAMES=$(sed -n 's/.* \([0-9]*\) frames, a state line every \([0-9]*\)\..*/\1/p' "$ST/expected.h")
EVERY=$(sed -n 's/.* \([0-9]*\) frames, a state line every \([0-9]*\)\..*/\2/p' "$ST/expected.h")
[ -n "$FRAMES" ] && [ -n "$EVERY" ] || { echo "speedcheck: no frame counts in expected.h"; exit 2; }
mkdir -p "$OUT"
# The menu, one "label|opt|arg" line per entry, in menu order.
sed -n 's/^  { "\([^"]*\)", "\([^"]*\)", "\([^"]*\)", "[^"]*" },$/\1|\2|\3/p' \
  "$ST/expected.h" > "$OUT/menu.txt"

fail=0
IFS_SAVE=$IFS; IFS=,; set -- $ENTRIES; IFS=$IFS_SAVE
for label in "$@"; do
  line=$(grep -n "^$label|" "$OUT/menu.txt" | head -n 1)
  [ -n "$line" ] || { echo "$label: not on the menu"; fail=1; continue; }
  index=$(( ${line%%:*} - 1 ))
  rest=${line#*:}; rest=${rest#*|}
  opt=${rest%%|*} arg=${rest#*|}
  tag=$(echo "$label" | tr -c 'A-Za-z0-9.\n' _)

  # The PC reference, from the disc directory with the 3DO's arguments.
  (cd "$ST/disc" && "$REFSIM" -H sim -T sim/headless.tcl -S 7 "$opt" "$arg" \
     -f "$FRAMES" -e "$EVERY") > "$OUT/$tag.ref"

  # The 3DO: Down `index` times on the menu, then A. The menu appears by
  # frame 600; each press is held 2 frames, 10 frames apart.
  presses="" f=600 k=0
  while [ $k -lt $index ]; do
    presses="$presses --press $f:2:down"; f=$((f + 10)); k=$((k + 1))
  done
  presses="$presses --press $f:2:a"
  # At most 4 video frames a sim frame, as Kobe needs on the FZ-1, and
  # at most WALL seconds of real time (default 20 minutes), so a hung
  # run fails long before the CI job's own limit.
  "$OPRUN" --core "$CORE" --system "$SYS" --iso "$ISO" \
    --frames $((f + 4 * FRAMES)) --wall-timeout "${WALL:-1200}" $presses \
    --log "$OUT/$tag.log" --until "rt: exit" > "$OUT/$tag.oprun" || {
    echo "$label: emulator run failed: $(cat "$OUT/$tag.oprun")"; fail=1; continue; }
  # The sim's output: from the reference's header line to its stop line.
  sed -n '/^# refsim /,/^# stopped/p' "$OUT/$tag.log" > "$OUT/$tag.3do"

  if [ -s "$OUT/$tag.3do" ] && cmp -s "$OUT/$tag.ref" "$OUT/$tag.3do"; then
    echo "$label: identical, $(grep -c '^[0-9]' "$OUT/$tag.ref") state lines, last $(grep '^[0-9]' "$OUT/$tag.ref" | tail -n 1)"
  else
    echo "$label: DIFFERENT"; diff "$OUT/$tag.ref" "$OUT/$tag.3do" | head -n 10 || true
    fail=1
  fi
done
exit $fail
