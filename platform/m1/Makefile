# SPDX-License-Identifier: GPL-3.0-or-later
# M1 ISO: a static city on screen, scrolling across all 120x100 tiles.
# Run inside the pinned image: container/run.sh make -C platform/m1
#
# Compile and link flags are the devkit's release flags and library list,
# as in spike/fz1boot. The disc base (Portfolio OS, boot code, signatures)
# is the devkit's takeme/, copied from the image and never committed.

HERE := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
UP   := $(abspath $(HERE)/../..)
OUT  := $(UP)/build/m1
GEN  := $(OUT)/gen
DISC := $(OUT)/disc
ISO  := $(OUT)/micropolis-m1.iso
REF  := $(UP)/ref/micropolis-activity
XPM  := $(REF)/images/tiles.xpm
TOOLS := $(UP)/tools/m1
VIDEO := $(UP)/platform/video

REFOUT := $(UP)/build/ref-gcc-O0
REFSIM := $(REFOUT)/refsim
MAPSUM := $(OUT)/refsim-mapsum

DK      := $(TDO_DEVKIT_PATH)
LIBPATH := $(DK)/lib
INCFLAGS := -I$(DK)/include/3do -I$(DK)/include/community -I$(VIDEO) -I$(GEN)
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

SCENARIOS := 111 222 333 444 555 666 777 888

all: $(ISO)

$(OUT)/disc.stamp:
	test -n "$(DK)" && test -d "$(DK)/takeme"
	rm -rf $(DISC)
	mkdir -p $(DISC)/m1 $(DISC)/scenarios $(DISC)/cities
	cp -a $(DK)/takeme/. $(DISC)/
	touch $@

# Tiles and palette, for the disc and for render.py.
$(GEN)/tiles.4bpp $(GEN)/tiles.plut &: $(TOOLS)/tiles4.py $(XPM)
	python3 $(TOOLS)/tiles4.py $(XPM) $(GEN)

# Always ask ref/build's make, which tracks the reference's sources, so
# expected.h follows any change to the reference (as spike/fz1speed).
$(REFSIM): FORCE
	$(MAKE) -C $(UP)/ref/build

$(OUT)/refmapsum.o: $(TOOLS)/refmapsum.c
	mkdir -p $(OUT)
	gcc -m32 -std=c89 -pedantic -Wall -Werror -c $< -o $@

$(MAPSUM): $(REFSIM) $(OUT)/refmapsum.o
	gcc -m32 -no-pie -Wl,--wrap=gettimeofday -Wl,--wrap=RandomlySeedRand \
	  -Wl,--wrap=DoSimInit -o $@ $(REFOUT)/sim/*.o $(REFOUT)/tcl/libtcl.o \
	  $(REFOUT)/hl/*.o $(REFOUT)/hn/*.o $(OUT)/refmapsum.o -lm

$(GEN)/expected.h: $(TOOLS)/expected.sh $(MAPSUM)
	mkdir -p $(GEN)
	sh $(TOOLS)/expected.sh $(MAPSUM) $(REF) > $@.tmp
	mv $@.tmp $@

$(OUT)/mapview.o: $(VIDEO)/mapview.c $(VIDEO)/mapview.h
	armcc $(INCFLAGS) $(CFLAGS) -c $< -o $@

$(OUT)/main.o: $(HERE)/main.c $(VIDEO)/mapview.h $(GEN)/expected.h
	armcc $(INCFLAGS) $(CFLAGS) -c $< -o $@

$(DISC)/LaunchMe: $(OUT)/main.o $(OUT)/mapview.o $(OUT)/disc.stamp
	armlink -o $@ $(LDFLAGS) $(STARTUP) $(LIBS) $(OUT)/main.o \
	  $(OUT)/mapview.o > $(OUT)/link.log
	modbin --name=micropolis-m1 --stack=$(STACKSIZE) $@ $@

$(OUT)/files.stamp: $(OUT)/disc.stamp $(GEN)/tiles.4bpp $(GEN)/tiles.plut
	cp $(GEN)/tiles.4bpp $(GEN)/tiles.plut $(DISC)/m1/
	for s in $(SCENARIOS); do cp $(REF)/res/snro.$$s $(DISC)/scenarios/; done
	cp $(REF)/cities/*.cty $(DISC)/cities/
	touch $@

$(ISO): $(DISC)/LaunchMe $(OUT)/files.stamp
	3dt pack $(DISC) -o $@
	@ls -l $@

# M1's frame-buffer check: the ISO run headless in Opera must equal
# render.py at the 5 check positions. Needs image r4 or later (the Opera
# core) and tools/emu/oprun.
OPERA_CORE ?= /opt/opera/opera_libretro.so

fbcheck: $(ISO) $(GEN)/tiles.4bpp $(GEN)/tiles.plut
	$(MAKE) -C $(UP)/tools/emu
	mkdir -p $(OUT)/emu-sys
	rm -rf $(OUT)/fbcheck
	sh $(TOOLS)/fbcheck.sh $(UP)/build/emu/oprun $(OPERA_CORE) \
	  $(OUT)/emu-sys $(ISO) $(GEN) $(OUT)/fbcheck

clean:
	rm -rf $(OUT)

.PHONY: all clean fbcheck FORCE

FORCE:
