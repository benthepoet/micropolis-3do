# SPDX-License-Identifier: GPL-3.0-or-later
# M0a FZ-1 speed test ISO: the original simulation, built with Norcroft,
# timed frame by frame on the 3DO.
#
# Run in the pinned container: container/run.sh make -C spike/fz1speed
#
# The program is spike/armrefsim's refsim: the same unmodified sources,
# flags, seams and runtime, so it computes the same states as the gcc
# reference (spike/armrefsim/compare.sh). Objects are taken from that
# build, except three files compiled again with timing renames:
#   sim.c        -DSimFrame=st_SimFrame -DMoveObjects=st_MoveObjects
#   tk_events.c  -DTclRealEval=st_TclRealEval
#   driver.c     -Dmain=hl_main (st3do.c's main starts it)
# st3do.c replaces rt_arm.s (the ARMulator entry and semihosting SWIs).
# The link is Portfolio's: the devkit's cstartup, libraries and flags.

ROOT    := $(abspath ../..)
UP      := $(ROOT)/ref/micropolis-activity
SIMDIR  := $(UP)/src/sim
PATCHES := $(ROOT)/ref/patches/headless
ARS     := $(ROOT)/spike/armrefsim
ARSOUT  := $(ROOT)/build/armrefsim
HERE    := $(ROOT)/spike/fz1speed
OUT     := $(ROOT)/build/fz1speed
DISC    := $(OUT)/disc
ISO     := $(OUT)/micropolis-speedtest.iso
REFSIM  := $(ROOT)/build/ref-gcc-O0/refsim

FRAMES := 38400
EVERY  := 768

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
STACKSIZE := 262144

# armrefsim's objects, less the three rebuilt here and its entry.
SIM_OBJS := $(patsubst $(ARSOUT)/sim/sim.o,$(OUT)/sim.o, \
              $(addprefix $(ARSOUT)/sim/,$(SIM_SRCS:.c=.o)))
SIM_OBJS := $(patsubst %/s_eval.o,%/s_eval.o $(ARSOUT)/rt/bug001_pad.o,$(SIM_OBJS))
TCL_OBJS := $(addprefix $(ARSOUT)/tcl/,$(TCL_SRCS:.c=.o))
HL_OBJS  := $(ARSOUT)/hl/toolkit_stubs.o $(OUT)/tk_events.o $(OUT)/driver.o \
            $(ARSOUT)/hl/statehash.o $(ARSOUT)/hn/mps.o
RT_OBJS  := $(addprefix $(ARSOUT)/rt/,rt_div.o rt_ctype.o $(RT_C:.c=.o))
FP_OBJS  := $(ARSOUT)/fp/softfp.o $(ARSOUT)/fp/norcroft_abi.o
OBJS     := $(OUT)/st3do.o $(RT_OBJS) $(SIM_OBJS) $(TCL_OBJS) $(HL_OBJS) $(FP_OBJS)

.PHONY: all clean armrefsim FORCE
all: $(ISO)

armrefsim:
	$(MAKE) -C $(ARS)

$(OBJS): | armrefsim

# Always ask ref/build's make, which tracks the reference and patch-layer
# sources, so expected.h follows any change to the reference. make
# re-reads the binary's time afterwards, so an up-to-date reference
# doesn't regenerate expected.h.
$(REFSIM): FORCE
	$(MAKE) -C $(ROOT)/ref/build

$(OUT)/sim.o: $(SIMDIR)/sim.c | $(OUT)
	armcc $(ARMCFLAGS) $(UPDEFS) -W $(SIM_INC) $(SEEDWRAP) -Dmain=upstream_main \
	  -DSimFrame=st_SimFrame -DMoveObjects=st_MoveObjects -c $< -o $@

$(OUT)/tk_events.o: $(PATCHES)/tk_events.c | $(OUT)
	armcc $(ARMCFLAGS) $(UPDEFS) $(SIM_INC) -DTclRealEval=st_TclRealEval -c $< -o $@

$(OUT)/driver.o: $(PATCHES)/driver.c $(ROOT)/tests/harness/mps.h | $(OUT)
	armcc $(ARMCFLAGS) $(UPDEFS) $(SIM_INC) -I$(ROOT)/tests/harness -Dmain=hl_main -c $< -o $@

$(OUT)/st3do.o: $(HERE)/st3do.c $(OUT)/expected.h $(ARS)/rt/rt.h $(HERE)/Makefile | $(OUT)
	armcc $(ARMCFLAGS) -I$(DK)/include/3do -I$(OUT) -DST_STACKSIZE=$(STACKSIZE) -c $< -o $@

$(OUT)/expected.h: $(HERE)/expected.sh $(REFSIM) $(OUT)/disc.stamp
	sh $(HERE)/expected.sh $(REFSIM) $(DISC) $(FRAMES) $(EVERY) > $@.tmp
	mv $@.tmp $@

# The disc: the devkit's base files, then the reference's resources, the
# bundled cities and the headless script under sim/. res/dejavu-lgc is
# left out: its font file names are too long for the 3DO file system, and
# only the GUI uses the fonts.
$(OUT)/disc.stamp: | $(OUT)
	test -n "$(DK)" && test -d "$(DK)/takeme"
	rm -rf $(DISC)
	mkdir -p $(DISC)/sim
	cp -a $(DK)/takeme/. $(DISC)/
	cp -a $(UP)/res $(UP)/cities $(DISC)/sim/
	cd $(DISC)/sim/res && find dejavu-lgc -type f -delete && rmdir dejavu-lgc
	cp $(PATCHES)/headless.tcl $(DISC)/sim/
	touch $@

# cstartup.o comes after the program's objects. It defines exit, as
# rt_core.o does, and with -dupok the first definition wins; the
# runtime's exit must, so that every exit shows the results screen. Its
# ASMCODE area still goes first in the image, because armlink orders
# code areas by name. The checks after linking confirm both.
#
# BUG-001 pad: the same check as spike/armrefsim. st3do.c refers to the
# pad, so -remove keeps it.
$(DISC)/LaunchMe: $(OBJS) $(OUT)/disc.stamp
	armlink -o $@ $(LDFLAGS) -symbols $(OUT)/LaunchMe.sym $(OBJS) $(STARTUP) $(LIBS) \
	  > $(OUT)/link.log 2>&1 || { cat $(OUT)/link.log; exit 1; }
	@pv=$$(awk '$$1=="ProblemVotes"{print $$2}' $(OUT)/LaunchMe.sym); \
	 pad=$$(awk '$$1=="bug001_pad"{print $$2}' $(OUT)/LaunchMe.sym); \
	 if [ -z "$$pad" ] || [ $$((0x$$pv + 20)) -ne $$((0x$$pad)) ]; then \
	   echo "BUG-001 pad misplaced: ProblemVotes=$$pv bug001_pad=$$pad"; rm -f $@; exit 1; fi
	@hdr=$$(awk '$$1=="__my_3DOBinHeader"{print $$2}' $(OUT)/LaunchMe.sym); \
	 ex=$$(awk '$$1=="exit"{print $$2}' $(OUT)/LaunchMe.sym); \
	 core=$$(awk '$$1=="rt_halt"{print $$2}' $(OUT)/LaunchMe.sym); \
	 if [ "$$hdr" != 000080 ] || [ $$((0x$$ex)) -lt $$((0x$$core)) ]; then \
	   echo "link order: __my_3DOBinHeader=$$hdr (want 000080), exit=$$ex (want rt_core.o's, after rt_halt=$$core)"; \
	   rm -f $@; exit 1; fi
	modbin --name=micropolis-speedtest --stack=$(STACKSIZE) $@ $@

$(ISO): $(DISC)/LaunchMe
	3dt pack $(DISC) -o $@
	@ls -l $@

$(OUT):
	mkdir -p $@

clean:
	rm -rf $(OUT)

FORCE:
