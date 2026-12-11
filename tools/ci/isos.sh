#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The 3DO builds CI checks: each disc builds, a second clean build gives
# the same bytes, and the bytes are the ones recorded in iso-sha256.txt
# (the ISOs that were tested on the FZ-1; a change to one is a change to
# that file, made on purpose in the PR that causes it).
# Run inside the pinned container: container/run.sh sh tools/ci/isos.sh
set -e
cd "$(dirname "$0")/../.."
DIRS="spike/fz1boot spike/fz1speed platform/m1"
for d in $DIRS; do make -s -C "$d" clean >/dev/null; make -s -C "$d"; done
sha256sum build/fz1boot/*.iso build/fz1speed/*.iso build/m1/*.iso > build/isos.first
for d in $DIRS; do make -s -C "$d" clean >/dev/null; make -s -C "$d" >/dev/null; done
sha256sum build/fz1boot/*.iso build/fz1speed/*.iso build/m1/*.iso > build/isos.second
if cmp -s build/isos.first build/isos.second; then
  echo "reproducible: two clean builds are byte-identical"
else
  echo "NOT REPRODUCIBLE:"; diff build/isos.first build/isos.second; exit 1
fi
sha256sum -c tools/ci/iso-sha256.txt
