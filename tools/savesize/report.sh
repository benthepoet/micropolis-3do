#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Sums up a list of packed sizes. Fails if any is over the target.
# Usage: report.sh TARGET SIZES
awk -v target="$1" '
{ n++; sum += $1; if ($1 > target) over++
  if ($1 > max) { max = $1; name = $3 } }
END { sub(/.*\//, "", name)
  printf "%d cities, average %d bytes, largest %d (%s), over %d: %d\n",
    n, sum / n, max, name, target, over
  exit n == 0 || over > 0 }' "$2"
