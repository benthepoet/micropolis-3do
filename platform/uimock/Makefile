# SPDX-License-Identifier: GPL-3.0-or-later
# M1b: a disc that shows the interface mockups, to judge them on a CRT.
# Run inside the pinned image: container/run.sh make -C platform/uimock
#   check   every screen in Opera must equal the PC picture exactly
# Compiler and linker flags are platform/m1's.

HERE := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
UP   := $(abspath $(HERE)/../..)
OUT  := $(UP)/build/uimock
GEN  := $(OUT)/gen
DISC := $(OUT)/disc
ISO  := $(OUT)/micropolis-uimock.iso
REF  := $(UP)/ref/micropolis-activity
TOOLS := $(UP)/tools/ui

DK      := $(TDO_DEVKIT_PATH)
LIBPATH := $(DK)/lib
INCFLAGS := -I$(DK)/include/3do -I$(DK)/include/community -I$(GEN)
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

# The pictures. A string that does not fit stops the build here.
$(OUT)/screens.stamp: $(TOOLS)/mockups.py $(TOOLS)/font.py $(TOOLS)/lrform.py
	test -n "$(DK)" && test -d "$(DK)/takeme"
	rm -rf $(DISC) $(OUT)/png
	mkdir -p $(DISC) $(GEN)
	cp -a $(DK)/takeme/. $(DISC)/
	python3 $(TOOLS)/mockups.py $(REF) $(OUT)/png
	python3 $(TOOLS)/lrform.py $(OUT)/png $(DISC)/ui $(GEN)/screens.h
	touch $@

$(OUT)/main.o: $(HERE)/main.c $(OUT)/screens.stamp
	armcc $(INCFLAGS) $(CFLAGS) -c $< -o $@

$(DISC)/LaunchMe: $(OUT)/main.o
	armlink -o $@ $(LDFLAGS) $(STARTUP) $(LIBS) $(OUT)/main.o > $(OUT)/link.log
	modbin --name=micropolis-uimock --stack=$(STACKSIZE) $@ $@

$(ISO): $(DISC)/LaunchMe
	3dt pack $(DISC) -o $@
	@ls -l $@

OPERA_CORE ?= /opt/opera/opera_libretro.so

check: $(ISO)
	$(MAKE) -C $(UP)/tools/emu
	mkdir -p $(OUT)/emu-sys
	python3 $(TOOLS)/uicheck.py $(UP)/build/emu/oprun $(OPERA_CORE) \
	  $(OUT)/emu-sys $(ISO) $(OUT)/png $(OUT)/check

clean:
	rm -rf $(OUT)

.PHONY: all check clean
