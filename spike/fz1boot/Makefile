# SPDX-License-Identifier: GPL-3.0-or-later
# M0a FZ-1 boot test ISO: the original tile sheet on screen.
# Run inside the pinned image: container/run.sh make -C spike/fz1boot
#
# The compile and link flags are the devkit's own release flags and
# library list (3do-devkit Makefile at the pinned commit). The disc base
# (Portfolio OS, boot code, signatures) is the devkit's takeme/, copied
# from the image at build time and never committed.

HERE := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
UP   := $(abspath $(HERE)/../..)
OUT  := $(UP)/build/fz1boot
DISC := $(OUT)/disc
ISO  := $(OUT)/micropolis-boottest.iso
XPM  := $(UP)/ref/micropolis-activity/images/tiles.xpm

DK      := $(TDO_DEVKIT_PATH)
LIBPATH := $(DK)/lib
INCFLAGS := -I$(DK)/include/3do -I$(DK)/include/community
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

PAGES := 0 1 2 3
PNGS  := $(PAGES:%=$(OUT)/png/page%.png)
CELS  := $(PAGES:%=$(DISC)/tiles/page%.cel)

all: $(ISO)

$(OUT)/disc.stamp:
	test -n "$(DK)" && test -d "$(DK)/takeme"
	rm -rf $(DISC)
	mkdir -p $(DISC)/tiles
	cp -a $(DK)/takeme/. $(DISC)/
	touch $@

$(PNGS) &: $(HERE)/tilepages.py $(XPM)
	mkdir -p $(OUT)/png
	python3 $(HERE)/tilepages.py $(XPM) $(OUT)/png

$(DISC)/tiles/page%.cel: $(OUT)/png/page%.png $(OUT)/disc.stamp
	3it to-cel --bpp 16 -o $@ $<

$(OUT)/main.o: $(HERE)/main.c
	mkdir -p $(OUT)
	armcc $(INCFLAGS) $(CFLAGS) -c $< -o $@

$(DISC)/LaunchMe: $(OUT)/main.o $(OUT)/disc.stamp
	armlink -o $@ $(LDFLAGS) $(STARTUP) $(LIBS) $(OUT)/main.o > $(OUT)/link.log
	modbin --name=micropolis-boottest --stack=$(STACKSIZE) $@ $@

$(ISO): $(DISC)/LaunchMe $(CELS)
	3dt pack $(DISC) -o $@
	@ls -l $@

# Each cel, converted back to PNG, must match its source page at 5 bits
# per channel.
check: $(CELS)
	for p in $(PAGES); do \
	  3it to-png -o $(OUT)/png/back$$p.png $(DISC)/tiles/page$$p.cel > /dev/null && \
	  python3 $(HERE)/celcheck.py $(OUT)/png/page$$p.png $(OUT)/png/back$$p.png || exit 1; \
	done

clean:
	rm -rf $(OUT)

.PHONY: all check clean
