# SPDX-License-Identifier: GPL-3.0-or-later
# The port's script runner on the PC (README.md). In the pinned image:
#   container/run.sh make -C platform/runner          # build/runner/O0/portsim
#   container/run.sh make -C platform/runner check    # the golden traces
#   container/run.sh make -C platform/runner random   # random scripts
HERE := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
UP   := $(abspath $(HERE)/../..)
OUT  := $(UP)/build/runner
HARNESS := $(UP)/tests/harness

CORE := $(patsubst $(UP)/core/%.c,core/%.o,$(wildcard $(UP)/core/*.c))
GAME := $(patsubst $(UP)/platform/%.c,%.o,$(wildcard $(UP)/platform/game/*.c))
OBJS := $(CORE) $(GAME) runner/runner.o runner/host.o runner/statehash.o mps.o
HDRS := $(wildcard $(UP)/core/*.h $(UP)/platform/game/*.h $(HERE)/*.h) \
        $(HARNESS)/mps.h $(UP)/ref/patches/headless/statelist.h

# The reference's code generation flags, in strict C89 (CLAUDE.md), at each
# level the reference is checked at.
PCFLAGS := -m32 -fno-pie -msse2 -mfpmath=sse -std=c89 -pedantic -fwrapv \
  -fno-strict-aliasing -ffp-contract=off -Wall -Wextra -Werror \
  -Wno-maybe-uninitialized
LEVELS := O0 O2

.PHONY: all check random clean
all: $(LEVELS:%=$(OUT)/%/portsim)

define build
$(OUT)/$(1)/portsim: $(OBJS:%=$(OUT)/$(1)/%)
	gcc -m32 -no-pie -o $$@ $$^

# The state hash reads the generator's state, which is static in the file.
# The reference's builds give it the same name.
$(OUT)/$(1)/core/rand.o: $(UP)/core/rand.c $(HDRS)
	@mkdir -p $$(@D)
	gcc $(PCFLAGS) -$(1) -Dstatic= -Dnext=ref_rand_next -c $$< -o $$@

$(OUT)/$(1)/core/%.o: $(UP)/core/%.c $(HDRS)
	@mkdir -p $$(@D)
	gcc $(PCFLAGS) -$(1) -c $$< -o $$@

$(OUT)/$(1)/mps.o: $(HARNESS)/mps.c $(HDRS)
	@mkdir -p $$(@D)
	gcc $(PCFLAGS) -$(1) -c $$< -o $$@

$(OUT)/$(1)/%.o: $(UP)/platform/%.c $(HDRS)
	@mkdir -p $$(@D)
	gcc $(PCFLAGS) -$(1) -DRUNNER='"pc gcc-$(1)"' -c $$< -o $$@
endef
$(foreach l,$(LEVELS),$(eval $(call build,$(l))))

check: all
	$(MAKE) -s -C $(UP)/ref/build CC=gcc OPT=-O0
	cd $(UP) && sh platform/runner/check.sh $(LEVELS)

random: $(OUT)/O0/portsim
	$(MAKE) -s -C $(UP)/ref/build CC=gcc OPT=-O0
	cd $(UP) && python3 $(HERE)/random_scripts.py $(FIRST) $(COUNT)

clean:
	rm -rf $(OUT)
