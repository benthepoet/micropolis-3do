# SPDX-License-Identifier: GPL-3.0-or-later
# The ported simulation core. Run in the pinned container:
#   container/run.sh make -C core            # PC and 3DO builds
#   container/run.sh make -C core compare    # against the original
#   container/run.sh make -C core compare FUNCTION=Rand
ROOT := $(abspath ..)
OUT  := $(ROOT)/build/core
CMP  := $(ROOT)/tests/harness/compare

SRCS  := g_ani.c g_smmaps.c rand.c s_alloc.c s_disast.c s_eval.c s_fileio.c s_gen.c s_init.c s_msg.c s_power.c s_scan.c \
         s_sim.c s_traf.c s_zone.c sim.c w_sound.c w_sprite.c w_stubs.c w_tk.c \
         w_budget.c w_con.c w_editor.c w_eval.c w_graph.c w_keys.c w_map.c w_tool.c w_resrc.c w_sim.c w_update.c w_util.c w_x.c
CASES := rand.c seed.c alloc.c gen.c scan.c power.c traffic.c zone.c sprite.c sound.c mapscan.c frame.c util.c disaster.c message.c heads.c budget.c eval.c loop.c con.c settings.c tools.c screen.c start.c files.c

# The reference's code generation flags, in strict C89 (CLAUDE.md).
PCFLAGS := -m32 -fno-pie -msse2 -mfpmath=sse -std=c89 -pedantic -fwrapv \
  -fno-strict-aliasing -ffp-contract=off -O0 -Wall -Wextra -Werror
# As every 3DO build here.
ARMCFLAGS := -O2 -zpno_check_stack -bigend -za1 -zi4 -fpu none -arch 3 \
             -apcs 3/32/nofp/swst/wide/softfp
# The 3DO's own C library headers. Without -I armcc uses its built-in ones,
# meant for ARM's library (3do-devkit docs/devnotes). The core includes
# only the C library's, by "name.h", never <name.h>.
ARMCFLAGS += -I$(TDO_DEVKIT_PATH)/include/3do
# No core header may share a name with one there: "name.h" looks in core/
# first, so the core's would hide the library's.
ifeq ($(TDO_DEVKIT_PATH),)
ARMCHECK = $(error TDO_DEVKIT_PATH is not set: build in the container)
endif

PC  := $(SRCS:%.c=$(OUT)/pc/%.o)
ARM := $(SRCS:%.c=$(OUT)/arm/%.o)
CASEOBJS := $(CASES:%.c=$(OUT)/cases/%.o)
# The comparison engine, and its stand-in for the platform.
EXTRA := $(OUT)/compare.o $(OUT)/cases/seams.o $(OUT)/cases/state.o
CITY_DIR := $(ROOT)/ref/micropolis-activity/cities

.PHONY: all compare notices includes clean
all: notices includes $(PC) $(ARM)

notices:
	python3 $(ROOT)/tools/ci/notices.py

# armcc takes <name.h> from its built-in headers (see ARMCFLAGS).
includes:
	@if grep -n '^[[:space:]]*#[[:space:]]*include[[:space:]]*<' $(SRCS) *.h; \
	then echo 'includes: the core must include "name.h", not <name.h>'; \
	exit 1; else echo 'includes: OK'; fi

compare: $(PC) $(CASEOBJS) $(EXTRA)
	$(MAKE) -s -C $(ROOT)/ref/build CC=gcc OPT=-O0
	python3 $(CMP)/build.py $(ROOT)/build/ref-gcc-O0 $(OUT)/compare \
	  $(PC) -- $(CASEOBJS) -- $(EXTRA)
	$(OUT)/compare $(FUNCTION)

$(OUT)/pc/%.o: %.c sim.h w_sim.h platform_api.h
	@mkdir -p $(@D)
	gcc $(PCFLAGS) -c $< -o $@

$(OUT)/arm/%.o: %.c sim.h w_sim.h platform_api.h
	$(ARMCHECK)
	@mkdir -p $(@D)
	armcc $(ARMCFLAGS) -c $< -o $@

$(OUT)/cases/%.o: $(ROOT)/tests/compare/%.c $(CMP)/compare.h $(ROOT)/tests/compare/state.h w_sim.h
	@mkdir -p $(@D)
	gcc $(PCFLAGS) -I$(CMP) -DCITY_DIR='"$(CITY_DIR)"' -c $< -o $@

$(OUT)/compare.o: $(CMP)/compare.c $(CMP)/compare.h
	@mkdir -p $(@D)
	gcc $(PCFLAGS) -c $< -o $@

clean:
	rm -rf $(OUT)
