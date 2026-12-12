#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Shows that fmap.py check fails on planted mistakes in classes.txt, each
# for the right reason. Run inside the pinned container, after
# `make -C ref/build`: container/run.sh sh tools/fmap/plant.sh
set -e
cd "$(dirname "$0")/../.."
mkdir -p build/fmap
T=build/fmap/planted.txt
bad=0

# plant <what> <sed edit> <text the check must print>
plant() {
  sed "$2" tools/fmap/classes.txt > "$T"
  if cmp -s "$T" tools/fmap/classes.txt; then
    echo "$1: the edit changed nothing"; bad=1; return
  fi
  if out=$(python3 tools/fmap/fmap.py check "$T" 2>&1); then
    echo "$1: NOT CAUGHT"; bad=1
  elif echo "$out" | grep -qF "$3"; then
    echo "$1: caught"
  else
    echo "$1: failed for another reason:"; echo "$out"; bad=1
  fi
}

plant "a function the source doesn't have" \
  's/^core tools: ChalkTool/core tools: ChalkToolz/' \
  'no function ChalkToolz'
plant "a function classed twice" \
  's/^core budget: CollectTax/core budget: CollectTax SimFrame/' \
  'SimFrame is classified twice'
plant "a core function that draws" \
  's/^split loop: DoUpdateMap/core loop: DoUpdateMap/' \
  'DoUpdateMap is core but needs DrawMap'
plant "a core function that calls a platform one" \
  's/^core budget: makeDollarDecimalStr/platform ui: makeDollarDecimalStr/' \
  '(core) reaches makeDollarDecimalStr'
plant "a split function with no seam" \
  's/^core loop: DoNewMap/split loop: DoNewMap/' \
  'DoNewMap is split but has no seam'
plant "tile animation lost behind a drawing seam" \
  's/^file g_ani.c core anim/file g_ani.c platform video/' \
  'DoUpdateEditor leaves to its seam'
plant "a setting whose write is lost" \
  's/SimCmdTaxRate SimCmdFireFund/SimCmdFireFund/' \
  "SimCmdTaxRate isn't ported but writes CityTax"
plant "a store into the map that is lost" \
  's/ SimCmdResetDynamic SimCmdFill/ SimCmdResetDynamic/' \
  "SimCmdFill isn't ported but stores into Map"
plant "a map that is out of date" \
  's/^note FindPTele: never called/note FindPTele: changed/' \
  'is not what'
exit $bad
