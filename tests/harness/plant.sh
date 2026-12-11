#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The dump tool's own test (PORT_PLAN M0c: "the dump tool points at a
# deliberately planted difference"). Runs on the host; builds and runs go
# through container/run.sh. Tier 1 runs it on every PR.
#
# It copies ref/ and tests/harness/ into build/plant/src, changes one line
# of the upstream copy there (never ref/ itself), builds that refsim, and
# runs firstdiff.py on smoke-city: the reference against the planted
# build. The report must name the first frame and the planted values.
set -e
cd "$(dirname "$0")/../.."
P=build/plant
REF="build/ref-gcc-O0/refsim -H ref/micropolis-activity -T ref/patches/headless/headless.tcl"

# The plant: GetCRVal (s_zone.c:294) puts land value 80 in class 1
# instead of 2. Kobe first builds a zone at that value at frame 436: the
# residential zone centred on tile 59,41 grows one class lower, so its
# nine tiles are 36 lower (ResPlop: 4 * 9 per class).
F=ref/micropolis-activity/src/sim/s_zone.c
OLD='  if (LVal < 80) return (1);'
NEW='  if (LVal < 81) return (1);'
rm -rf "$P"
mkdir -p "$P/src/tests"
tar -c ref | tar -x -C "$P/src"
cp -r tests/harness "$P/src/tests/"
[ "$(grep -cxF "$OLD" "$P/src/$F")" = 1 ] || { echo "plant: site not found"; exit 1; }
sed -i "s/^  if (LVal < 80) return (1);\$/$NEW/" "$P/src/$F"
[ "$(grep -cxF "$NEW" "$P/src/$F")" = 1 ] || { echo "plant: not applied"; exit 1; }
container/run.sh make -s -C ref/build CC=gcc OPT=-O0 >/dev/null
container/run.sh make -s -C "$P/src/ref/build" CC=gcc OPT=-O0 >/dev/null

set +e
container/run.sh python3 tests/harness/firstdiff.py \
  tests/scripts/m0c/smoke-city.mps --a "$REF" --b "$REF" \
  --b-dir "$P/src" > "$P/report.txt"
rc=$?
set -e
cat "$P/report.txt"
fail() { echo "plant: FAIL: $*"; exit 1; }
[ $rc = 1 ] || fail "expected a difference (rc 1), got rc $rc"
grep -qx 'first difference: frame 436 (frames before it are identical)' \
  "$P/report.txt" || fail "not frame 436"
grep -qx 'state at the end of frame 436: 9 values differ' "$P/report.txt" ||
  fail "not 9 values"
grep -qx '  Map                9' "$P/report.txt" || fail "not all in Map"
grep -qx '  Map\[59\]\[41\]: 30051 (a)  30015 (b)' "$P/report.txt" ||
  fail "zone centre 59,41 not reported"
echo "plant: OK, the dump tool found the planted GetCRVal change"
