# SPDX-License-Identifier: GPL-3.0-or-later
# The ported simulation core. Run in the pinned container:
#   container/run.sh make -C core            # PC and 3DO builds
#   container/run.sh make -C core compare    # against the original
#   container/run.sh make -C core compare FUNCTION=Rand
ROOT := $(abspath ..)
OUT  := $(ROOT)/build/core
CMP  := $(ROOT)/tests/harness/compare

SRCS  := rand.c s_sim.c
CASES := rand.c seed.c

# The reference's code generation flags, in strict C89 (CLAUDE.md).
PCFLAGS := -m32 -fno-pie -msse2 -mfpmath=sse -std=c89 -pedantic -fwrapv \
  -fno-strict-aliasing -ffp-contract=off -O0 -Wall -Wextra -Werror
# As every 3DO build here.
ARMCFLAGS := -O2 -zpno_check_stack -bigend -za1 -zi4 -fpu none -arch 3 \
             -apcs 3/32/nofp/swst/wide/softfp

PC  := $(SRCS:%.c=$(OUT)/pc/%.o)
ARM := $(SRCS:%.c=$(OUT)/arm/%.o)
CASEOBJS := $(CASES:%.c=$(OUT)/cases/%.o)

.PHONY: all compare notices clean
all: notices $(PC) $(ARM)

notices:
	python3 $(ROOT)/tools/ci/notices.py

compare: $(PC) $(CASEOBJS) $(OUT)/compare.o
	$(MAKE) -s -C $(ROOT)/ref/build CC=gcc OPT=-O0
	python3 $(CMP)/build.py $(ROOT)/build/ref-gcc-O0 $(OUT)/compare \
	  $(PC) -- $(CASEOBJS) -- $(OUT)/compare.o
	$(OUT)/compare $(FUNCTION)

$(OUT)/pc/%.o: %.c sim.h platform_api.h
	@mkdir -p $(@D)
	gcc $(PCFLAGS) -c $< -o $@

$(OUT)/arm/%.o: %.c sim.h platform_api.h
	@mkdir -p $(@D)
	armcc $(ARMCFLAGS) -c $< -o $@

$(OUT)/cases/%.o: $(ROOT)/tests/compare/%.c $(CMP)/compare.h
	@mkdir -p $(@D)
	gcc $(PCFLAGS) -I$(CMP) -c $< -o $@

$(OUT)/compare.o: $(CMP)/compare.c $(CMP)/compare.h
	@mkdir -p $(@D)
	gcc $(PCFLAGS) -c $< -o $@

clean:
	rm -rf $(OUT)
