#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Shows that manifest.py fails on planted mistakes, each for the right
# reason. Run inside the pinned container, after `make -C ref/build`:
# container/run.sh sh tools/fmap/plant-manifest.sh
set -e
cd "$(dirname "$0")/../.."
mkdir -p build/fmap
M=build/fmap/STATE_MANIFEST
bad=0

# plant <what> <sed edit> <text the check must print>
plant() {
  sed "$2" tests/STATE_MANIFEST > "$M"
  if cmp -s tests/STATE_MANIFEST "$M"; then
    echo "$1: the edit changed nothing"; bad=1; return
  fi
  if out=$(python3 tools/fmap/manifest.py "$M" 2>&1); then
    echo "$1: NOT CAUGHT"; bad=1
  elif echo "$out" | grep -qF "$3"; then
    echo "$1: caught"
  else
    echo "$1: failed for another reason:"; echo "$out"; bad=1
  fi
}

plant "a global on no line" '/^hash s16 FloodCnt$/d' \
  "s_disast.c FloodCnt: 1 in the source, 0 in the manifest"
plant "a global on two lines" 's/^hash s16 FloodCnt$/&\n&/' \
  "s_disast.c FloodCnt: 1 in the source, 2 in the manifest"
plant "a global the source doesn't have" 's/^hash s16 FloodCnt$/&\nhash s16 FloodCount/' \
  "FloodCount: not the name of one core global"
plant "a wrong width" 's/^hash s32 CityTime$/hash s16 CityTime/' \
  "CityTime: the manifest gives 2 bytes, the source 4"
plant "a short array" 's/^hash s16 ProblemVotes\[10\]$/hash s16 ProblemVotes[9]/' \
  "ProblemVotes: the manifest gives 18 bytes, the source 20"
plant "state called a constant table" \
  's/^hash s16 FloodCnt$//; s/^table s_disast.c:/& FloodCnt/' \
  "s_disast.c FloodCnt is listed as a table but isn't constant"
plant "core state called platform" \
  's/^hash s16 FloodCnt$/platform s_disast.c: FloodCnt/' \
  "s_disast.c FloodCnt is core in the function map"
plant "no reason for leaving a global out" 's/^leave sim: .*/leave sim:/' \
  "no reason given"
plant "a sprite field on no line" '/^sprite s32 sound_count$/d' \
  "sprite.sound_count is on 0 lines"
plant "a view field of the wrong type" 's/^view s32 skip$/view s16 skip/' \
  "view.skip: the manifest says s16, the source int"
plant "a wrong worked example" 's/^vector s16 -2 5 7/vector s16 -2 7 5/' \
  "vector s16 -2 7 5 hashes to"
plant "a change to the list not written to statelist.h" \
  's/^hash s32 sim_loops$//; s/^hash s16 Spdcycle$/&\nhash s32 sim_loops/' \
  "statelist.h is not what the manifest"
plant "a hash line after the sprites" \
  's/^hash s32 sim_loops$//; s/^view s32 visible$/&\nhash s32 sim_loops/' \
  "hash lines come first"
exit $bad
