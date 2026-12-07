#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Check that every Norcroft soft-float or long long helper referenced by
# the given AOF objects is exported by norcroft_abi.o. Run it on every
# Norcroft-built object set (the M0a probe now; core/ from M2 on), so a
# helper the expression tests never exercised shows up here, not as a
# link error. Run in the pinned container.
#   platform/softfp/check_helpers.sh build/softfp/norcroft_abi.o obj.o...
# Exit 0 if complete; 1 and a list of missing helpers otherwise.
set -e
abi=$1
shift
exports=$(decaof -s "$abi" | awk -F' *: *' '/: Global/ {print $1}' | sort -u)
refs=$(for o in "$@"; do decaof -s "$o"; done |
       awk -F' *: *' '/: External reference/ {print $1}' |
       grep -E '^_(d|f|ll)[a-z0-9_]+$' | grep -v -E '^_fprintf$|^_fputc$' |
       sort -u)
missing=""
for r in $refs; do
  echo "$exports" | grep -qx "$r" || missing="$missing $r"
done
echo "helpers referenced: $(echo $refs | wc -w); exported: $(echo $exports | wc -w)"
if [ -n "$missing" ]; then
  echo "MISSING:$missing"
  exit 1
fi
echo "all referenced helpers are exported"
