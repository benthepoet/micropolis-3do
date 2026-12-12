# SPDX-License-Identifier: GPL-3.0-or-later
# HUD blend test disc (M1b). Run inside the pinned image:
#   container/run.sh make -C spike/hudblend         the ISO
#   container/run.sh make -C spike/hudblend check   timings and pictures in Opera

HERE := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
UP   := $(abspath $(HERE)/../..)
OUT  := $(UP)/build/hudblend
DISC := $(OUT)/disc
ISO  := $(OUT)/micropolis-hudblend.iso
REF  := $(UP)/ref/micropolis-activity

DK      := $(TDO_DEVKIT_PATH)
LIBPATH := $(DK)/lib
INCFLAGS := -I$(UP)/platform/video -I$(DK)/include/3do -I$(DK)/include/community
CFLAGS  := -O2 -zpno_check_stack -bigend -za1 -zi4 -fpu none -arch 3 \
           -apcs 3/32/nofp/swst/wide/softfp -DNDEBUG=1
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
STACKSIZE := 8192


all: $(ISO)

$(OUT)/files.stamp: $(HERE)/hudcel.py $(UP)/tools/ui/mockups.py $(UP)/tools/ui/font.py $(UP)/tools/m1/tiles4.py
	test -n "$(DK)" && test -d "$(DK)/takeme"
	rm -rf $(DISC)
	mkdir -p $(DISC)/m1 $(DISC)/hud $(DISC)/cities
	cp -a $(DK)/takeme/. $(DISC)/
	python3 $(UP)/tools/m1/tiles4.py $(REF)/images/tiles.xpm $(DISC)/m1
	python3 $(HERE)/hudcel.py $(REF) $(OUT)
	cp $(OUT)/hud.solid $(OUT)/hud.glass $(DISC)/hud/
	cp $(REF)/cities/kamakura.cty $(DISC)/cities/
	touch $@

$(OUT)/main.o: $(HERE)/main.c $(UP)/platform/video/mapview.c $(UP)/platform/video/mapview.h $(OUT)/files.stamp
	armcc $(INCFLAGS) $(CFLAGS) -c $< -o $@

$(DISC)/LaunchMe: $(OUT)/main.o
	armlink -o $@ $(LDFLAGS) $(STARTUP) $(LIBS) $(OUT)/main.o > $(OUT)/link.log
	modbin --name=micropolis-hudblend --stack=$(STACKSIZE) $@ $@

$(ISO): $(DISC)/LaunchMe
	3dt pack $(DISC) -o $@
	@ls -l $@

OPERA_CORE ?= /opt/opera/opera_libretro.so

# The timed runs end about frame 2500. C hides the text; A steps through
# the versions: no HUD, solid, solid cut, glass. Then the view moves off
# the tile grid, where solid and solid cut must still look the same.
check: $(ISO)
	$(MAKE) -C $(UP)/tools/emu
	mkdir -p $(OUT)/emu-sys
	$(UP)/build/emu/oprun --core $(OPERA_CORE) --system $(OUT)/emu-sys \
	  --iso $(ISO) --frames 3500 --log $(OUT)/console.log \
	  --shot 2990:$(OUT)/got_results.rgb555 \
	  --press 3000:5:c --shot 3030:$(OUT)/got_none.rgb555 \
	  --press 3050:5:a --shot 3080:$(OUT)/got_solid.rgb555 \
	  --press 3100:5:a --shot 3130:$(OUT)/got_cut.rgb555 \
	  --press 3150:5:a --shot 3180:$(OUT)/got_glass.rgb555 \
	  --press 3200:10:right --press 3220:7:down \
	  --press 3250:5:a --press 3300:5:a --shot 3330:$(OUT)/off_solid.rgb555 \
	  --press 3350:5:a --shot 3380:$(OUT)/off_cut.rgb555
	grep "^hudblend:" $(OUT)/console.log
	cmp $(OUT)/got_none.rgb555 $(OUT)/want_none.rgb555
	cmp $(OUT)/got_solid.rgb555 $(OUT)/want_solid.rgb555
	cmp $(OUT)/got_cut.rgb555 $(OUT)/want_solid.rgb555
	cmp $(OUT)/got_glass.rgb555 $(OUT)/want_glass.rgb555
	! cmp -s $(OUT)/off_solid.rgb555 $(OUT)/want_solid.rgb555
	cmp $(OUT)/off_solid.rgb555 $(OUT)/off_cut.rgb555
	@echo "all four versions identical to the PC pictures"

clean:
	rm -rf $(OUT)

.PHONY: all check clean
