#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Shows that floats.py fails on planted mistakes, each for the right
# reason. Run inside the pinned container, after `make -C ref/build`:
# container/run.sh sh tools/fmap/plant-floats.sh
set -e
cd "$(dirname "$0")/../.."
mkdir -p build/fmap
DOC=build/fmap/floats.md
CLS=build/fmap/floats-classes.txt
bad=0

# plant <what> <file to edit> <sed edit> <text the check must print>
plant() {
  cp docs/FLOATS.md "$DOC"
  cp tools/fmap/classes.txt "$CLS"
  case "$2" in doc) f=$DOC;; classes) f=$CLS;; esac
  cp "$f" "$f.orig"
  sed -i "$3" "$f"
  if cmp -s "$f" "$f.orig"; then
    echo "$1: the edit changed nothing"; bad=1; return
  fi
  if out=$(python3 tools/fmap/floats.py "$DOC" "$CLS" 2>&1); then
    echo "$1: NOT CAUGHT"; bad=1
  elif echo "$out" | grep -qF "$4"; then
    echo "$1: caught"
  else
    echo "$1: failed for another reason:"; echo "$out"; bad=1
  fi
}

plant "a function missing from the tables" doc \
  '/^| `SendMessages`/d' \
  "SendMessages uses floating point and isn't in the tables"
plant "the function listed outside the tables is missing" doc \
  's/^`InitNewView` sets/It sets/' \
  "InitNewView uses floating point and isn't in the tables"
plant "a function listed that uses no floats" doc \
  's/^| `SendMessages`/| `SendMes`, `SendMessages`/' \
  "SendMes is in the tables but isn't a ported function"
plant "a ported function that calls the math library" classes \
  's/^core loop: DoNewEditor/core loop: DoNewEditor HandleAutoGoto/' \
  'HandleAutoGoto calls sqrt, atan2, cos, sin'
exit $bad
