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

clean:
	rm -f $(OUT)/oprun

.PHONY: all clean
