# SPDX-License-Identifier: GPL-3.0-or-later
# Time-slicing prototype: the speed-test program (spike/fz1speed) with a
# second task drawing the map. See docs/TIMESLICE.md. Run in the pinned
# container:
#   container/run.sh make -C spike/timeslice run
#   container/run.sh make -C spike/timeslice run FAST=1
#
# One disc for each drawing rate in RATES (vertical blanks a picture; 0
# draws nothing). Each runs Kobe for RUN_FRAMES frames in Opera and must
# end in the gcc reference's state.

run:

# The speed test's objects, disc, flags and libraries. Its paths work
# from here too.
include ../fz1speed/Makefile

RATES := 0 1 2 3 4
RUN_FRAMES := 3840
# 1 for the faster animateTiles.
FAST := 0
TS    := $(ROOT)/spike/timeslice
TSOUT := $(ROOT)/build/timeslice
VIDEO := $(ROOT)/platform/video
REST  := $(patsubst %/w_editor.o,$(TSOUT)/w_editor.o,$(filter-out $(OUT)/st3do.o,$(OBJS)))
TSINC := -I$(DK)/include/3do -I$(DK)/include/community -I$(VIDEO)

.PHONY: run
.PRECIOUS: $(TSOUT)/rate%-$(FAST).iso $(TSOUT)/slice%-$(FAST).o
run: $(RATES:%=$(TSOUT)/rate%-$(FAST).iso)
	$(MAKE) -C $(ROOT)/tools/emu
	printf '%s\n' $(RATES) | xargs -P 8 -I{} sh $(TS)/run.sh $(ROOT) {} $(FAST)
	for r in $(RATES); do grep '^timeslice:' $(TSOUT)/rate$$r-$(FAST).log; done

$(TSOUT)/gen/expected.h: $(HERE)/expected.sh $(REFSIM) $(OUT)/disc.stamp
	mkdir -p $(TSOUT)/gen
	sh $(HERE)/expected.sh $(REFSIM) $(DISC) $(RUN_FRAMES) $(EVERY) > $@

$(TSOUT)/st3do.o: $(HERE)/st3do.c $(TSOUT)/gen/expected.h
	armcc $(ARMCFLAGS) -I$(DK)/include/3do -I$(TSOUT)/gen -DST_SLICE \
	  -DFRAMES_50_YEARS=$(RUN_FRAMES)L -DST_STACKSIZE=$(STACKSIZE) -c $< -o $@

$(TSOUT)/w_editor.o: $(SIMDIR)/w_editor.c | armrefsim $(TSOUT)/gen/expected.h
	armcc $(ARMCFLAGS) $(UPDEFS) -W $(SIM_INC) $(SEEDWRAP) \
	  -DanimateTiles=sl_animateTiles -c $< -o $@

$(TSOUT)/mapview.o: $(VIDEO)/mapview.c $(VIDEO)/mapview.h | $(TSOUT)/gen/expected.h
	armcc $(ARMCFLAGS) $(TSINC) -c $< -o $@

$(TSOUT)/slice%-$(FAST).o: $(TS)/slice.c $(VIDEO)/mapview.h | $(TSOUT)/gen/expected.h
	armcc $(ARMCFLAGS) $(TSINC) -DSL_EVERY=$* -DSL_FAST=$(FAST) -c $< -o $@

$(TSOUT)/rate%-$(FAST).iso: $(TSOUT)/slice%-$(FAST).o $(TSOUT)/st3do.o $(TSOUT)/mapview.o $(REST) $(OUT)/disc.stamp
	rm -rf $(TSOUT)/disc$*-$(FAST)
	cp -a $(DISC) $(TSOUT)/disc$*-$(FAST)
	mkdir -p $(TSOUT)/disc$*-$(FAST)/m1
	python3 $(ROOT)/tools/m1/tiles4.py $(UP)/images/tiles.xpm $(TSOUT)/disc$*-$(FAST)/m1
	armlink -o $(TSOUT)/disc$*-$(FAST)/LaunchMe $(LDFLAGS) $(TSOUT)/slice$*-$(FAST).o \
	  $(TSOUT)/st3do.o $(TSOUT)/mapview.o $(REST) $(STARTUP) $(LIBS) \
	  > $(TSOUT)/link$*-$(FAST).log 2>&1 || { cat $(TSOUT)/link$*-$(FAST).log; exit 1; }
	modbin --name=timeslice --stack=$(STACKSIZE) $(TSOUT)/disc$*-$(FAST)/LaunchMe \
	  $(TSOUT)/disc$*-$(FAST)/LaunchMe
	3dt pack $(TSOUT)/disc$*-$(FAST) -o $@
