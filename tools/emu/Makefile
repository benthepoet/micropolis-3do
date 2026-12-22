# SPDX-License-Identifier: GPL-3.0-or-later
# tools/emu: oprun, the headless Opera runner for emulator tests.
# Run inside the pinned image (r4 or later has the Opera core):
#   container/run.sh make -C tools/emu
HERE := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
UP   := $(abspath $(HERE)/../..)
OUT  := $(UP)/build/emu
OPERA_INC := /opt/opera/include

all: $(OUT)/oprun

# libretro.h needs bool and the fixed-width integer types, so this is
# gnu89 rather than strict c89 (CLAUDE.md's C89 rule is for our own
# code; the header is libretro's).
$(OUT)/oprun: $(HERE)/oprun.c
	test -f $(OPERA_INC)/libretro.h
	mkdir -p $(OUT)
	gcc -std=gnu89 -Wall -Wextra -Werror -O2 -I$(OPERA_INC) $< -o $@ -ldl

OPERA_CORE ?= /opt/opera/opera_libretro.so
ST := $(UP)/build/fz1speed

# Tier 2 on the M0a speed-test disc (speedcheck.sh). ENTRIES picks menu
# labels, comma-separated, given on make's command line (an exported
# variable doesn't reach the container), e.g.
#   container/run.sh make -C tools/emu speedcheck ENTRIES="Scenario 1,City kobe.cty"
# Default Scenarios 1-8. WALL is the real-time limit for each run, in
# seconds (default 1200).
speedcheck: $(OUT)/oprun
	$(MAKE) -C $(UP)/spike/fz1speed
	mkdir -p $(OUT)/sys
	rm -rf $(OUT)/speedcheck
	ENTRIES="$(ENTRIES)" WALL="$(WALL)" sh $(HERE)/speedcheck.sh $(OUT)/oprun $(OPERA_CORE) $(OUT)/sys $(ST) \
	  $(UP)/build/ref-gcc-O0/refsim $(OUT)/speedcheck

clean:
	rm -f $(OUT)/oprun

# Tier 2 on the 3DO test-mode disc (scriptcheck.py): every script in
# Opera gives the PC reference's result file, and the crash display
# reports its two planted failures.
#   container/run.sh make -C tools/emu scriptcheck
TM := $(UP)/build/testmode
scriptcheck: $(OUT)/oprun
	$(MAKE) -C $(UP)/platform/testmode
	mkdir -p $(OUT)/sys
	rm -rf $(OUT)/scriptcheck
	python3 $(HERE)/scriptcheck.py $(OUT)/oprun $(OPERA_CORE) $(OUT)/sys $(TM) \
	  $(OUT)/scriptcheck

# The long scripts (tests/scripts/long), every SHARDS-th from number SHARD,
# counted from 0. .github/workflows/long.yml runs every shard.
#   container/run.sh make -C tools/emu longcheck SHARD=0 SHARDS=13
SHARD  ?= 0
SHARDS ?= 13
LONG = $(shell cd $(UP) && find tests/scripts/long -name '*.mps' | LC_ALL=C sort | \
         awk 'NR % $(SHARDS) == ($(SHARD) + 1) % $(SHARDS)')
longcheck: $(OUT)/oprun
	test -n "$(LONG)"
	$(MAKE) -C $(UP)/platform/testmode SCRIPTS="$(LONG)"
	mkdir -p $(OUT)/sys
	rm -rf $(OUT)/longcheck
	python3 $(HERE)/scriptcheck.py $(OUT)/oprun $(OPERA_CORE) $(OUT)/sys $(TM) \
	  $(OUT)/longcheck 6000 only

.PHONY: all clean speedcheck scriptcheck longcheck
