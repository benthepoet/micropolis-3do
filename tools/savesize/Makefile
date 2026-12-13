# SPDX-License-Identifier: GPL-3.0-or-later
# Save sizes: packs real cities with platform/save/citypack.c and checks
# them (docs/SAVE_SIZES.md). Run in the pinned container:
#
#   container/run.sh make -C tools/savesize check   # bundled cities, PC
#   container/run.sh make -C tools/savesize time    # on the 3DO, in Opera
#   container/run.sh make -C tools/savesize mature  # and 192 aged cities

UP   := $(abspath ../..)
HERE := $(UP)/tools/savesize
OUT  := $(UP)/build/savesize
PACK := $(UP)/platform/save
REF  := $(UP)/ref/micropolis-activity
CITIES := $(sort $(wildcard $(REF)/cities/*.cty)) $(wildcard $(REF)/res/snro.*)
# The target for a save (PORT_PLAN, "Saves").
TARGET := 8192

CFLAGS := -std=c89 -pedantic -Wall -Wextra -Werror -O2

# ---- PC ----
.PHONY: check mature time clean
check: $(OUT)/savesize $(OUT)/savesize32 $(OUT)/packtest
	$(OUT)/packtest $(CITIES)
	$(OUT)/savesize $(CITIES) > $(OUT)/sizes.txt
	$(OUT)/savesize32 $(CITIES) > $(OUT)/sizes32.txt
	cmp $(OUT)/sizes.txt $(OUT)/sizes32.txt
	@sh $(HERE)/report.sh $(TARGET) $(OUT)/sizes.txt

mature: $(OUT)/savesize
	$(MAKE) -C $(UP)/ref/build
	cd $(UP) && python3 $(HERE)/corpus.py $(OUT)/corpus
	$(OUT)/savesize $(OUT)/corpus/*.cty > $(OUT)/mature.txt
	@sh $(HERE)/report.sh $(TARGET) $(OUT)/mature.txt

$(OUT)/savesize: $(HERE)/savesize.c $(PACK)/citypack.c $(PACK)/citypack.h
	mkdir -p $(OUT)
	gcc $(CFLAGS) -I$(PACK) -o $@ $(HERE)/savesize.c $(PACK)/citypack.c

$(OUT)/savesize32: $(HERE)/savesize.c $(PACK)/citypack.c $(PACK)/citypack.h
	mkdir -p $(OUT)
	gcc $(CFLAGS) -m32 -I$(PACK) -o $@ $(HERE)/savesize.c $(PACK)/citypack.c

$(OUT)/packtest: $(HERE)/packtest.c $(PACK)/citypack.c $(PACK)/citypack.h
	mkdir -p $(OUT)
	gcc $(CFLAGS) -g -fsanitize=address,undefined -fno-sanitize-recover \
	  -I$(PACK) -o $@ $(HERE)/packtest.c $(PACK)/citypack.c

# ---- 3DO ----
# Flags and libraries as in spike/fz1boot/Makefile.
DISC := $(OUT)/disc
ISO  := $(OUT)/savetime.iso
DK   := $(TDO_DEVKIT_PATH)
ARMCFLAGS := -O2 -zpno_check_stack -bigend -za1 -zi4 -fpu none -arch 3 \
             -apcs 3/32/nofp/swst/wide/softfp -DNDEBUG=1 \
             -I$(DK)/include/3do -I$(DK)/include/community -I$(PACK) -I$(OUT)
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
# An ordinary city, the largest, the slowest and a busy scenario.
TIMED := $(REF)/cities/kobe.cty $(REF)/cities/haight.cty \
         $(REF)/cities/bluebird.cty $(REF)/res/snro.777

time: $(ISO)
	$(MAKE) -C $(UP)/tools/emu
	$(UP)/build/emu/oprun --core /opt/opera/opera_libretro.so \
	  --system $(UP)/build/emu/sys --iso $(ISO) --frames 36000 \
	  --wall-timeout 1200 --until "savetime: done" \
	  --log $(OUT)/savetime.log > $(OUT)/savetime.oprun
	grep '^savetime:.* bytes' $(OUT)/savetime.log
	test $$(grep -c '^savetime:.* MATCH' $(OUT)/savetime.log) = $(words $(TIMED))

$(OUT)/cities.h: $(OUT)/savesize $(TIMED)
	$(OUT)/savesize -h $(TIMED) > $@

$(OUT)/%.o: $(HERE)/%.c $(OUT)/cities.h $(PACK)/citypack.h
	armcc $(ARMCFLAGS) -c $< -o $@

$(OUT)/%.o: $(PACK)/%.c $(PACK)/citypack.h
	mkdir -p $(OUT)
	armcc $(ARMCFLAGS) -c $< -o $@

$(ISO): $(OUT)/savetime.o $(OUT)/citypack.o
	test -n "$(DK)" && test -d "$(DK)/takeme"
	rm -rf $(DISC)
	mkdir -p $(DISC)
	cp -a $(DK)/takeme/. $(DISC)/
	armlink -o $(DISC)/LaunchMe $(LDFLAGS) $(DK)/lib/3do/cstartup.o $(LIBS) \
	  $^ > $(OUT)/link.log 2>&1 || { cat $(OUT)/link.log; exit 1; }
	modbin --name=savetime --stack=8192 $(DISC)/LaunchMe $(DISC)/LaunchMe
	3dt pack $(DISC) -o $@

clean:
	rm -rf $(OUT)
