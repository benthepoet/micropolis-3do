#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# M0a spike: compile the pinned original sim sources with Norcroft ARM C
# (devkit production flags) and report each file's errors and warnings.
# Run in the pinned container: container/run.sh spike/norcroft/probe.sh [files...]
cd "$(dirname "$0")/../.."
SIM=ref/micropolis-activity/src/sim
OUT=build/norcroft-probe
mkdir -p "$OUT"
# Flags from the devkit Makefile (release build).
CFLAGS="-O2 -zpno_check_stack -bigend -za1 -zi4 -fpu none -arch 3 -apcs 3/32/nofp/swst/wide/softfp"
DEFS="-DIS_LINUX -DNO_AIRCRASH"
INC="-Ispike/norcroft/shim -I$SIM/headers -I$TDO_DEVKIT_PATH/include/3do"
FILES=${*:-"s_alloc s_disast s_eval s_fileio s_gen s_init s_msg s_power s_scan s_sim s_traf s_zone g_ani rand random w_sprite w_tool w_update w_util w_budget w_eval w_stubs w_con w_keys w_resrc w_sound w_graph"}
for f in $FILES; do
  armcc $CFLAGS $DEFS $INC -c $SIM/$f.c -o $OUT/$f.o > $OUT/$f.log 2>&1
  st=$?
  e=$(grep -c -E 'Error:|Serious error:|Fatal error:' $OUT/$f.log)
  w=$(grep -c -E 'Warning:' $OUT/$f.log)
  printf "%-10s exit=%d errors=%d warnings=%d\n" $f $st $e $w
done
