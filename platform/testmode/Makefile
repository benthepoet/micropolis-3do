# SPDX-License-Identifier: GPL-3.0-or-later
# The 3DO test-mode disc (PORT_PLAN, Test tiers; platform/testmode/README.md).
#
# Run in the pinned container: container/run.sh make -C platform/testmode
#
# Two programs:
#   LaunchMe  tm_launch.c: the menu, the results and the crash display.
#   tmrun     tm_child.c and, in M0c, spike/armrefsim's refsim: the same
#             objects spike/fz1speed links, with sim.c rebuilt so that
#             SimFrame is tm_SimFrame's and driver.c so that main is
#             hl_main.
# The disc keeps the PC's relative paths (ref/micropolis-activity,
# ref/patches/headless/headless.tcl, scripts/...), because the call log
# hashes the -H path (docs/SCRIPT_FORMAT.md, section 7). expected/ holds
# the gcc -O0 reference's result file for each script, run from the disc
# directory with the same arguments.

ROOT    := $(abspath ../..)
UP      := $(ROOT)/ref/micropolis-activity
SIMDIR  := $(UP)/src/sim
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

include $(ARS)/sources.mk

ARMCFLAGS := -O2 -zpno_check_stack -bigend -za1 -zi4 -fpu none -arch 3 \
             -apcs 3/32/nofp/swst/wide/softfp
UPDEFS  := -DIS_LINUX -DNO_AIRCRASH
SEEDWRAP := -DRandomlySeedRand=__wrap_RandomlySeedRand
SIM_INC := -I$(ARS)/posix -I$(ARSOUT)/xinc -I$(SIMDIR)/headers -I$(UP)/src/tcl \
           -I$(UP)/src/tclx/src -I$(UP)/src/tk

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

SIM_OBJS := $(patsubst $(ARSOUT)/sim/sim.o,$(OUT)/sim.o, \
              $(addprefix $(ARSOUT)/sim/,$(SIM_SRCS:.c=.o)))
SIM_OBJS := $(patsubst %/s_eval.o,%/s_eval.o $(ARSOUT)/rt/bug001_pad.o,$(SIM_OBJS))
TCL_OBJS := $(addprefix $(ARSOUT)/tcl/,$(TCL_SRCS:.c=.o))
HL_OBJS  := $(ARSOUT)/hl/toolkit_stubs.o $(ARSOUT)/hl/tk_events.o $(OUT)/driver.o \
            $(ARSOUT)/hl/statehash.o $(ARSOUT)/hn/mps.o
RT_OBJS  := $(addprefix $(ARSOUT)/rt/,rt_div.o rt_ctype.o $(RT_C:.c=.o))
FP_OBJS  := $(ARSOUT)/fp/softfp.o $(ARSOUT)/fp/norcroft_abi.o
RUN_OBJS := $(OUT)/tm_child.o $(RT_OBJS) $(SIM_OBJS) $(TCL_OBJS) $(HL_OBJS) $(FP_OBJS)

.PHONY: all clean armrefsim FORCE
all: $(ISO)

armrefsim:
	$(MAKE) -C $(ARS)

$(RUN_OBJS): | armrefsim

$(REFSIM): FORCE
	$(MAKE) -C $(ROOT)/ref/build

$(OUT)/sim.o: $(SIMDIR)/sim.c | $(OUT)
	armcc $(ARMCFLAGS) $(UPDEFS) -W $(SIM_INC) $(SEEDWRAP) -Dmain=upstream_main \
	  -DSimFrame=tm_SimFrame -c $< -o $@

$(OUT)/driver.o: $(PATCHES)/driver.c $(PATCHES)/headless.h $(ROOT)/tests/harness/mps.h | $(OUT)
	armcc $(ARMCFLAGS) $(UPDEFS) $(SIM_INC) -I$(ROOT)/tests/harness -Dmain=hl_main -c $< -o $@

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
	mkdir -p $(DISC)/ref/micropolis-activity $(DISC)/ref/patches/headless $(DISC)/expected
	cp -a $(DK)/takeme/. $(DISC)/
	cp -a $(UP)/res $(UP)/cities $(DISC)/ref/micropolis-activity/
	cd $(DISC)/ref/micropolis-activity/res && find dejavu-lgc -type f -delete && rmdir dejavu-lgc
	cp $(PATCHES)/headless.tcl $(DISC)/ref/patches/headless/
	cd $(ROOT) && for s in $(SCRIPTS); do \
	  d=$(DISC)/scripts/$${s#tests/scripts/}; mkdir -p $$(dirname $$d); cp $$s $$d; done
	cd $(DISC) && find scripts -name '*.mps' | LC_ALL=C sort > scripts/LIST
	cd $(DISC) && for s in $$(cat scripts/LIST); do \
	  n=$$(basename $$s .mps); \
	  $(REFSIM) -H ref/micropolis-activity -T ref/patches/headless/headless.tcl \
	    -r $$s > expected/$$n.res || exit 1; done
	touch $@

# As spike/fz1speed: cstartup.o after the program's objects so the
# runtime's exit wins (-dupok), and the BUG-001 pad and link order checked.
$(DISC)/tmrun: $(RUN_OBJS) $(OUT)/disc.stamp
	armlink -o $@ $(LDFLAGS) -symbols $(OUT)/tmrun.sym $(RUN_OBJS) $(STARTUP) $(LIBS) \
	  > $(OUT)/tmrun.link.log 2>&1 || { cat $(OUT)/tmrun.link.log; exit 1; }
	@pv=$$(awk '$$1=="ProblemVotes"{print $$2}' $(OUT)/tmrun.sym); \
	 pad=$$(awk '$$1=="bug001_pad"{print $$2}' $(OUT)/tmrun.sym); \
	 if [ -z "$$pad" ] || [ $$((0x$$pv + 20)) -ne $$((0x$$pad)) ]; then \
	   echo "BUG-001 pad misplaced: ProblemVotes=$$pv bug001_pad=$$pad"; rm -f $@; exit 1; fi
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
