#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Run the original GUI game (with the pace probe) on a virtual X display
# and step it through every speed at every priority.
#
# Usage, in the pinned container: spike/guipace/run.sh CITY LOG [SECONDS]
#   CITY     a file under ref/micropolis-activity/cities, e.g. kobe.cty
#   LOG      where the probe writes its samples
#   SECONDS  time at each setting (default 33: 3 to settle, 30 measured)
#
# The game is driven only through its own Tcl procs, typed into its -t
# console the way a user at a terminal would: DoLoadCity and UIStartLoad
# (the menu's load-and-play path), then SetPriority (what the Priority
# menu calls) and sim Speed. The pinned UI has no Speed menu, so speeds 1
# and 2 are reachable only from this console. -t needs a terminal, so
# `script` provides one.
set -e
CITY=$1
LOG=$2
SECS=${3:-33}
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
OUT=$ROOT/build/guigame
HOME_DIR=$OUT/home

# SIMHOME: the pinned resources, unchanged, by symlink.
rm -rf "$HOME_DIR"
mkdir -p "$HOME_DIR"
for d in res images cities manual; do
  ln -s "$ROOT/ref/micropolis-activity/$d" "$HOME_DIR/$d"
done

Xvfb :99 -screen 0 1280x1024x24 -nolisten tcp >/dev/null 2>&1 &
XPID=$!
trap 'kill $XPID 2>/dev/null' EXIT
sleep 2

commands() {
  sleep 6
  echo "DoLoadCity cities/$CITY"
  sleep 3
  echo "UIStartLoad"
  sleep 5
  for prio in 0 1 2 3 4; do
    for speed in 1 2 3; do
      echo "SetPriority $prio"
      echo "sim Speed $speed"
      sleep "$SECS"
    done
  done
  echo 'puts stdout "PACE DONE year=[sim Year]"'
  sleep 1
}

cd "$HOME_DIR"
total=$((6 + 3 + 5 + 15 * SECS + 10))
commands | SIMHOME=$HOME_DIR DISPLAY=:99 PACE_LOG=$LOG \
  timeout "$total" script -qfec "$OUT/sim-pace -t" /dev/null \
  > "$LOG.console" 2>&1 || true
grep -q "PACE DONE" "$LOG.console" || { echo "run.sh: game did not finish; see $LOG.console"; exit 1; }
