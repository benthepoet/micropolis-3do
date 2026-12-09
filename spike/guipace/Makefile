# SPDX-License-Identifier: GPL-3.0-or-later
# M0a: measure the original GUI game's pace at each speed and priority.
#
#   container/run.sh make -C spike/guipace          # build the game
#   container/run.sh make -C spike/guipace measure  # run it (about 18 min)
#
# The game is built from a copy of ref/micropolis-activity/src with its
# own makefiles, unchanged; only CC is set (32-bit, gnu89, and the glibc
# shim in svid_compat.h). probe.o is linked in as one extra object.

HERE := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
ROOT := $(abspath $(HERE)/../..)
OUT  := $(ROOT)/build/guigame
SRC  := $(OUT)/src
GAMECC := gcc -m32 -fno-pie -no-pie -std=gnu89 -fcommon -w \
          -include $(HERE)/svid_compat.h
CITIES := kobe.cty haight.cty
SECS ?= 33

.PHONY: all measure clean
all: $(OUT)/sim-pace

# Rebuilds when the shim or the pinned source changes.
UPSTREAM_SRC := $(shell find $(ROOT)/ref/micropolis-activity/src -type f)
$(OUT)/upstream.stamp: $(HERE)/svid_compat.h $(UPSTREAM_SRC)
	rm -rf $(SRC)
	mkdir -p $(OUT)
	cp -a $(ROOT)/ref/micropolis-activity/src $(SRC)
	$(MAKE) -C $(SRC) all CC="$(GAMECC)" YACC="bison -y" > $(OUT)/make.log 2>&1 \
	  || { tail -30 $(OUT)/make.log; exit 1; }
	touch $@

$(OUT)/probe.o: $(HERE)/probe.c | $(OUT)/upstream.stamp
	gcc -m32 -fno-pie -O2 -Wall -c $< -o $@

# Same objects as upstream's `sim` link (src/sim/makefile: SRCS), plus probe.o.
$(OUT)/sim-pace: $(OUT)/upstream.stamp $(OUT)/probe.o
	cd $(SRC)/sim && gcc -m32 -no-pie \
	  $$($(MAKE) -s -p -n sim 2>/dev/null | sed -n 's/^SRCS = //p' | head -1 | sed 's/\.c/.o/g') \
	  $(OUT)/probe.o ../tclx/libtk.a ../tclx/libtcl.a \
	  -lm -lX11 -lXext -lXpm -lpthread -o $@

measure: $(OUT)/sim-pace
	for c in $(CITIES); do \
	  sh $(HERE)/run.sh $$c $(OUT)/pace-$${c%.cty}.log $(SECS) || exit 1; \
	  echo "## $$c"; python3 $(HERE)/pace.py $(OUT)/pace-$${c%.cty}.log; echo; \
	done | tee $(OUT)/pace.md

clean:
	rm -rf $(OUT)
