# SPDX-License-Identifier: GPL-3.0-or-later
# The 3DO test-mode disc (PORT_PLAN, Test tiers; platform/testmode/README.md).
#
# Run in the pinned container: container/run.sh make -C platform/testmode
#
# Two programs:
#   LaunchMe  tm_launch.c: the menu, the results and the crash display.
#   tmrun     tm_child.c and the port: core/, platform/game and the script
#             runner (platform/runner), the same sources Tier 1 runs on the
#             PC, on the small C runtime of spike/armrefsim. sim.c is built
#             so that its SimFrame is tm_child.c's, and w_editor.c its
#             animateTiles: each reports or times the call.
# The disc keeps the PC's relative paths (ref/micropolis-activity,
# scripts/...), because the call log hashes the -H path
# (docs/SCRIPT_FORMAT.md, section 7). expected/ holds the gcc -O0
# reference's result file for each script, run from the root of the tree
# with the same -H and script.

ROOT    := $(abspath ../..)
UP      := $(ROOT)/ref/micropolis-activity
PATCHES := $(ROOT)/ref/patches/headless
ARS     := $(ROOT)/spike/armrefsim
ARSOUT  := $(ROOT)/build/armrefsim
HERE    := $(ROOT)/platform/testmode
OUT     := $(ROOT)/build/testmode
DISC    := $(OUT)/disc
ISO     := $(OUT)/micropolis-test.iso
REFSIM  := $(ROOT)/build/ref-gcc-O0/refsim
# tests/scripts/long is left out: one of its 50-year runs takes the emulator
# six to eight minutes, so .github/workflows/long.yml runs them. SCRIPTS=... on make's command line picks others.
SCRIPTS := $(shell cd $(ROOT) && find tests/scripts -name '*.mps' | grep -v '^tests/scripts/long/' | LC_ALL=C sort)

# The FZ-1's own set (Tier 3): every kind of event, in about 17
# minutes.
TIER3 := smoke-city smoke-scenario smoke-tools tools-small tools-airport tools-big \
         tools-chalk tools-drags tools-edges tools-overlap budget-menu \
         city-missing level-3 disasters-yokohama lost games-timers

# A disc of other scripts (SCRIPTS=...) may lack some; the usual one may not.
TIER3_MISSING := $(if $(filter command line,$(origin SCRIPTS)),true,{ echo "TIER3: no script $$s" >&2; exit 1; })

include $(ARS)/sources.mk

ARMCFLAGS := -O2 -zpno_check_stack -bigend -za1 -zi4 -fpu none -arch 3 \
             -apcs 3/32/nofp/swst/wide/softfp

DK      := $(TDO_DEVKIT_PATH)
LIBPATH := $(DK)/lib
LDFLAGS := -match 0x1 -nodebug -noscanlib -nozeropad -verbose -remove \
           -aif -reloc -dupok -ro-base 0
STARTUP := $(LIBPATH)/3do/cstartup.o
LIBS := $(addprefix $(LIBPATH)/3do/, \
          3dlib.lib audio.lib codec.lib compression.lib cpluslib.lib \
          DataAcq.lib DataAcqShuttle.lib DS.lib DSShuttle.lib \
          exampleslib.lib filesystem.lib graphics.lib input.lib \
          international.lib intmath.lib lib3do.lib music.lib mvelib.lib \
          operamath.lib pgl.lib string.lib Subscriber.lib swi.lib) \
        $(addprefix $(LIBPATH)/community/, \
          cpplib.lib example_folio.lib svc_funcs.lib svc_mem.lib libc.lib)
RUN_STACK    := 262144
LAUNCH_STACK := 16384

PORT_HDRS := $(wildcard $(ROOT)/core/*.h $(ROOT)/platform/game/*.h $(ROOT)/platform/runner/*.h) \
             $(ROOT)/tests/harness/mps.h $(PATCHES)/statelist.h
PORT_OBJS := $(patsubst $(ROOT)/%.c,$(OUT)/%.o,$(wildcard $(ROOT)/core/*.c $(ROOT)/platform/game/*.c)) \
             $(addprefix $(OUT)/platform/runner/,runner.o host.o statehash.o) $(OUT)/tests/harness/mps.o
RT_OBJS  := $(addprefix $(ARSOUT)/rt/,rt_div.o rt_ctype.o $(RT_C:.c=.o))
FP_OBJS  := $(ARSOUT)/fp/softfp.o $(ARSOUT)/fp/norcroft_abi.o
RUN_OBJS := $(OUT)/tm_child.o $(RT_OBJS) $(PORT_OBJS) $(FP_OBJS)

.PHONY: all clean runtime FORCE
all: $(ISO)

runtime:
	$(MAKE) -C $(ARS) $(RT_OBJS) $(FP_OBJS)

$(RT_OBJS) $(FP_OBJS): | runtime

$(REFSIM): FORCE
	$(MAKE) -C $(ROOT)/ref/build

# The 3DO's C library headers, for the core's "name.h" (core/Makefile).
$(OUT)/core/%.o: $(ROOT)/core/%.c $(PORT_HDRS) $(HERE)/Makefile
	@mkdir -p $(@D)
	armcc $(ARMCFLAGS) -I$(DK)/include/3do $(PORT_$*) -c $< -o $@
PORT_sim := -DSimFrame=tm_SimFrame
PORT_w_editor := -DanimateTiles=tm_animateTiles
# The state hash reads the generator's state by this name (platform/runner).
PORT_rand := -Dstatic= -Dnext=ref_rand_next

$(OUT)/platform/%.o: $(ROOT)/platform/%.c $(PORT_HDRS) $(HERE)/Makefile
	@mkdir -p $(@D)
	armcc $(ARMCFLAGS) -Dmain=hl_main -DRUNNER='"3do armcc"' -c $< -o $@

$(OUT)/tests/%.o: $(ROOT)/tests/%.c $(PORT_HDRS) $(HERE)/Makefile
	@mkdir -p $(@D)
	armcc $(ARMCFLAGS) -c $< -o $@

$(OUT)/tm_child.o: $(HERE)/tm_child.c $(HERE)/tm_msg.h $(ARS)/rt/rt.h | $(OUT)
	armcc $(ARMCFLAGS) -I$(DK)/include/3do -c $< -o $@

$(OUT)/tm_launch.o: $(HERE)/tm_launch.c $(HERE)/tm_msg.h | $(OUT)
	armcc $(ARMCFLAGS) -I$(DK)/include/3do -c $< -o $@

# Changes only when SCRIPTS does.
$(OUT)/scripts.txt: FORCE | $(OUT)
	@echo "$(SCRIPTS)" | cmp -s - $@ || echo "$(SCRIPTS)" > $@

# The disc's files, then the expected results from the PC reference.
$(OUT)/disc.stamp: $(OUT)/scripts.txt $(HERE)/Makefile $(PATCHES)/headless.tcl $(addprefix $(ROOT)/,$(SCRIPTS)) $(REFSIM) | $(OUT)
	test -n "$(DK)" && test -d "$(DK)/takeme"
	rm -rf $(DISC)
	mkdir -p $(DISC)/ref/micropolis-activity $(DISC)/expected
	cp -a $(DK)/takeme/. $(DISC)/
	cp -a $(UP)/res $(UP)/cities $(DISC)/ref/micropolis-activity/
	cd $(DISC)/ref/micropolis-activity/res && find dejavu-lgc -type f -delete && rmdir dejavu-lgc
	cd $(ROOT) && for s in $(SCRIPTS); do \
	  d=$(DISC)/scripts/$${s#tests/scripts/}; mkdir -p $$(dirname $$d); cp $$s $$d; done
	cd $(DISC) && find scripts -name '*.mps' | LC_ALL=C sort > scripts/LIST
	@n=$$(wc -l < $(DISC)/scripts/LIST); [ $$n -le 32 ] || { echo "$$n scripts: tm_launch.c's MAX_SCRIPTS is 32" >&2; exit 1; }
	cd $(DISC) && for s in $(TIER3); do grep "/$$s.mps" scripts/LIST || $(TIER3_MISSING); done > scripts/TIER3
	cd $(ROOT) && for s in $(SCRIPTS); do \
	  $(REFSIM) -H ref/micropolis-activity -T ref/patches/headless/headless.tcl \
	    -r $$s > $(DISC)/expected/$$(basename $$s .mps).res || exit 1; done
	touch $@

# As spike/fz1speed: cstartup.o after the program's objects so the
# runtime's exit wins (-dupok), and the link order checked.
$(DISC)/tmrun: $(RUN_OBJS) $(OUT)/disc.stamp
	armlink -o $@ $(LDFLAGS) -symbols $(OUT)/tmrun.sym $(RUN_OBJS) $(STARTUP) $(LIBS) \
	  > $(OUT)/tmrun.link.log 2>&1 || { cat $(OUT)/tmrun.link.log; exit 1; }
	@hdr=$$(awk '$$1=="__my_3DOBinHeader"{print $$2}' $(OUT)/tmrun.sym); \
	 ex=$$(awk '$$1=="exit"{print $$2}' $(OUT)/tmrun.sym); \
	 core=$$(awk '$$1=="rt_halt"{print $$2}' $(OUT)/tmrun.sym); \
	 if [ "$$hdr" != 000080 ] || [ $$((0x$$ex)) -lt $$((0x$$core)) ]; then \
	   echo "link order: __my_3DOBinHeader=$$hdr (want 000080), exit=$$ex (want rt_core.o's, after rt_halt=$$core)"; \
	   rm -f $@; exit 1; fi
	modbin --name=tmrun --stack=$(RUN_STACK) $@ $@

$(DISC)/LaunchMe: $(OUT)/tm_launch.o $(OUT)/disc.stamp
	armlink -o $@ $(LDFLAGS) $(OUT)/tm_launch.o $(STARTUP) $(LIBS) \
	  > $(OUT)/launch.link.log 2>&1 || { cat $(OUT)/launch.link.log; exit 1; }
	modbin --name=micropolis-test --stack=$(LAUNCH_STACK) $@ $@

$(ISO): $(DISC)/LaunchMe $(DISC)/tmrun
	3dt pack $(DISC) -o $@
	@ls -l $@

$(OUT):
	mkdir -p $@

clean:
	rm -rf $(OUT)

FORCE:
