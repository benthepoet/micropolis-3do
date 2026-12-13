# SPDX-License-Identifier: GPL-3.0-or-later
# M0b budget probe: measures free memory and the palette limit on the 3DO,
# in Opera (docs/BUDGETS.md). Run in the pinned container:
#   container/run.sh make -C spike/membudget run

UP   := $(abspath ../..)
HERE := $(UP)/spike/membudget
OUT  := $(UP)/build/membudget
# Flags and libraries as in spike/fz1boot/Makefile.
DISC := $(OUT)/disc
ISO  := $(OUT)/membudget.iso
DK   := $(TDO_DEVKIT_PATH)
ARMCFLAGS := -O2 -zpno_check_stack -bigend -za1 -zi4 -fpu none -arch 3 \
             -apcs 3/32/nofp/swst/wide/softfp -DNDEBUG=1 \
             -I$(DK)/include/3do -I$(DK)/include/community
LDFLAGS := -match 0x1 -nodebug -noscanlib -nozeropad -verbose -remove \
           -aif -reloc -dupok -ro-base 0
LIBS := $(addprefix $(DK)/lib/3do/, \
          3dlib.lib audio.lib codec.lib compression.lib cpluslib.lib \
          DataAcq.lib DataAcqShuttle.lib DS.lib DSShuttle.lib \
          exampleslib.lib filesystem.lib graphics.lib input.lib \
          international.lib intmath.lib lib3do.lib music.lib mvelib.lib \
          operamath.lib pgl.lib string.lib Subscriber.lib swi.lib) \
        $(addprefix $(DK)/lib/community/, \
          cpplib.lib example_folio.lib svc_funcs.lib svc_mem.lib libc.lib)

.PHONY: all run clean
all: $(ISO)

run: $(ISO)
	$(MAKE) -C $(UP)/tools/emu
	$(UP)/build/emu/oprun --core /opt/opera/opera_libretro.so \
	  --system $(UP)/build/emu/sys --iso $(ISO) --frames 3600 \
	  --wall-timeout 300 --until "budget: done" \
	  --log $(OUT)/run.log > $(OUT)/run.oprun
	grep '^budget:' $(OUT)/run.log

$(OUT)/main.o: $(HERE)/main.c
	mkdir -p $(OUT)
	armcc $(ARMCFLAGS) -c $< -o $@

$(ISO): $(OUT)/main.o
	test -n "$(DK)" && test -d "$(DK)/takeme"
	rm -rf $(DISC)
	mkdir -p $(DISC)
	cp -a $(DK)/takeme/. $(DISC)/
	armlink -o $(DISC)/LaunchMe $(LDFLAGS) $(DK)/lib/3do/cstartup.o $(LIBS) \
	  $^ > $(OUT)/link.log 2>&1 || { cat $(OUT)/link.log; exit 1; }
	modbin --name=membudget --stack=8192 $(DISC)/LaunchMe $(DISC)/LaunchMe
	3dt pack $(DISC) -o $@

clean:
	rm -rf $(OUT)
