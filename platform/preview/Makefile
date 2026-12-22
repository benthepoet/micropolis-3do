# SPDX-License-Identifier: GPL-3.0-or-later
# The preview disc: a running city (README.md). In the pinned image:
#   container/run.sh make -C platform/preview          # the disc
#   container/run.sh make -C platform/preview check    # in Opera
#   container/run.sh make -C platform/preview bench    # times the core
HERE := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
UP   := $(abspath $(HERE)/../..)
OUT  := $(UP)/build/preview
GEN  := $(OUT)/gen
REF  := $(UP)/ref/micropolis-activity
TOOLS := $(UP)/tools/m1
VIDEO := $(UP)/platform/video
ISO  := $(OUT)/micropolis-preview.iso
# The frame at which the check's disc stops.
STOP := 640
# Where its view is: two of the factories in anim.c are in it.
VIEW := SX=1552 SY=992
# 1 or 2 logs the drawing time, with or without the sprites (main.c).
DRAW_LOG := 0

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
STACKSIZE := 16384

CITIES := deadwood yokohama happisle med_isle wetcity kobe
CORE := $(patsubst $(UP)/core/%.c,%,$(wildcard $(UP)/core/*.c))
OBJS := $(OUT)/city.o $(OUT)/mapview.o $(OUT)/spriteview.o $(OUT)/anim.o \
        $(CORE:%=$(OUT)/core/%.o)
# The core's float operations call Norcroft's soft-float helpers, which the
# devkit lacks (docs/M0A_SOFTFLOAT.md).
SOFTFP := $(UP)/platform/softfp
OBJS += $(OUT)/softfp.o $(OUT)/norcroft_abi.o
PCFLAGS := -m32 -std=c89 -pedantic -fwrapv -fno-strict-aliasing \
  -ffp-contract=off -O0 -Wall -Wextra -Werror

.PHONY: all check bench clean
all: $(ISO)

$(GEN)/tiles.4bpp $(GEN)/tiles.plut &: $(TOOLS)/tiles4.py
	python3 $(TOOLS)/tiles4.py $(REF)/images/tiles.xpm $(GEN)

$(GEN)/sprites.4bpp $(GEN)/sprites.plut $(GEN)/sprites.h &: $(TOOLS)/sprites4.py
	python3 $(TOOLS)/sprites4.py $(REF)/images $(GEN)

$(OUT)/core/%.o: $(UP)/core/%.c $(wildcard $(UP)/core/*.h)
	@mkdir -p $(@D)
	armcc -I$(DK)/include/3do $(CFLAGS) -c $< -o $@

$(OUT)/softfp.o: $(SOFTFP)/softfp.c $(SOFTFP)/softfp.h
	@mkdir -p $(@D)
	armcc $(CFLAGS) -c $< -o $@

# The helpers take float arguments as Norcroft's call sites pass them, so
# they are built /narrow (docs/M0A_SOFTFLOAT.md).
$(OUT)/norcroft_abi.o: $(SOFTFP)/norcroft_abi.c $(SOFTFP)/softfp.h
	@mkdir -p $(@D)
	armcc $(subst /wide/,/narrow/,$(CFLAGS)) -c $< -o $@

$(OUT)/city.o: $(HERE)/city.c $(HERE)/city.h $(wildcard $(UP)/core/*.h)
	@mkdir -p $(@D)
	armcc $(CFLAGS) -c $< -o $@

$(OUT)/mapview.o: $(VIDEO)/mapview.c $(VIDEO)/mapview.h $(VIDEO)/anim.h
	@mkdir -p $(@D)
	armcc $(INCFLAGS) $(CFLAGS) -c $< -o $@

$(OUT)/spriteview.o: $(VIDEO)/spriteview.c $(VIDEO)/spriteview.h $(VIDEO)/sprite.h $(GEN)/sprites.h
	@mkdir -p $(@D)
	armcc $(INCFLAGS) $(CFLAGS) -c $< -o $@

$(OUT)/anim.o: $(VIDEO)/anim.c $(VIDEO)/anim.h
	@mkdir -p $(@D)
	armcc $(CFLAGS) -c $< -o $@

$(OUT)/main-%.o: $(HERE)/main.c $(HERE)/animsum.h $(HERE)/city.h $(VIDEO)/mapview.h $(VIDEO)/spriteview.h $(VIDEO)/anim.h
	@mkdir -p $(@D)
	armcc $(INCFLAGS) -I$(HERE) $(CFLAGS) -DSTOP_AFTER=$* $(VIEW:%=-DCHECK_%) -DDRAW_LOG=$(DRAW_LOG) -c $< -o $@

.SECONDARY:
# One disc for play (0), one that stops for the check.
$(OUT)/stop%.iso: $(OUT)/main-%.o $(OBJS) $(GEN)/tiles.4bpp $(GEN)/tiles.plut $(GEN)/sprites.4bpp $(GEN)/sprites.plut
	rm -rf $(OUT)/disc$*
	mkdir -p $(OUT)/disc$*/m1 $(OUT)/disc$*/cities $(OUT)/disc$*/res
	cp -a $(DK)/takeme/. $(OUT)/disc$*/
	cp $(GEN)/tiles.4bpp $(GEN)/tiles.plut $(GEN)/sprites.4bpp $(GEN)/sprites.plut $(OUT)/disc$*/m1/
	cp $(REF)/res/stri.301 $(OUT)/disc$*/res/
	cp $(CITIES:%=$(REF)/cities/%.cty) $(OUT)/disc$*/cities/
	armlink -o $(OUT)/disc$*/LaunchMe $(LDFLAGS) $(STARTUP) $(LIBS) \
	  $(OUT)/main-$*.o $(OBJS) > $(OUT)/link$*.log 2>&1 || { cat $(OUT)/link$*.log; exit 1; }
	modbin --name=micropolis-preview --stack=$(STACKSIZE) \
	  $(OUT)/disc$*/LaunchMe $(OUT)/disc$*/LaunchMe
	3dt pack $(OUT)/disc$* -o $@

$(ISO): $(OUT)/stop0.iso
	cp $< $@

$(OUT)/pc: $(HERE)/pc.c $(HERE)/animsum.h $(HERE)/city.c $(HERE)/city.h $(VIDEO)/anim.c $(VIDEO)/anim.h $(wildcard $(UP)/core/*.[ch])
	@mkdir -p $(@D)
	gcc $(PCFLAGS) $(HERE)/pc.c $(HERE)/city.c $(VIDEO)/anim.c $(UP)/core/*.c -o $@

# The same program on the original's functions instead of the port's.
R := $(UP)/build/ref-gcc-O0
.PHONY: FORCE
$(R)/refsim: FORCE
	$(MAKE) -C $(UP)/ref/build CC=gcc OPT=-O0

$(OUT)/original: $(HERE)/pc.c $(HERE)/animsum.h $(HERE)/city.c $(HERE)/city.h $(VIDEO)/anim.c $(VIDEO)/anim.h $(R)/refsim
	@mkdir -p $(@D)
	gcc $(PCFLAGS) -fno-pie -DORIGINAL -c $(HERE)/pc.c -o $(OUT)/pc-original.o
	gcc $(PCFLAGS) -fno-pie -c $(HERE)/city.c -o $(OUT)/city-original.o
	gcc $(PCFLAGS) -fno-pie -c $(VIDEO)/anim.c -o $(OUT)/anim-original.o
	# muldefs: pc.c's main and seed come first, before the reference driver's.
	gcc -m32 -no-pie -z muldefs -Wl,--wrap=gettimeofday \
	  -Wl,--wrap=RandomlySeedRand -o $@ $(OUT)/pc-original.o \
	  $(OUT)/city-original.o $(OUT)/anim-original.o $(R)/sim/*.o $(R)/tcl/libtcl.o $(R)/hl/*.o \
	  $(R)/hn/*.o -lm

OPERA_CORE ?= /opt/opera/opera_libretro.so
$(OUT)/animtest: $(HERE)/animtest.c $(HERE)/city.c $(VIDEO)/anim.c $(VIDEO)/anim.h $(wildcard $(UP)/core/*.[ch])
	@mkdir -p $(@D)
	gcc $(PCFLAGS) $(HERE)/animtest.c $(HERE)/city.c $(VIDEO)/anim.c $(UP)/core/*.c -o $@

$(OUT)/layout: $(HERE)/layout.c $(HERE)/city.c $(HERE)/city.h $(VIDEO)/anim.c $(VIDEO)/anim.h $(wildcard $(UP)/core/*.[ch])
	@mkdir -p $(@D)
	gcc $(PCFLAGS) $(HERE)/layout.c $(HERE)/city.c $(VIDEO)/anim.c $(UP)/core/*.c -o $@

check: $(OUT)/stop$(STOP).iso $(OUT)/pc $(OUT)/original $(OUT)/animtest $(OUT)/layout
	$(OUT)/animtest
	$(OUT)/layout 20000 $(REF)/res/stri.301 $(REF)/cities/*.cty $(REF)/res/snro.*
	$(MAKE) -C $(UP)/tools/emu
	sh $(HERE)/check.sh $(UP) $(OUT) $(OPERA_CORE) $(STOP) "$(CITIES)" $(VIEW)

# The core's speed, with nothing drawn (bench.c).
$(OUT)/bench.o: $(HERE)/bench.c $(HERE)/city.h $(wildcard $(UP)/core/*.h)
	@mkdir -p $(@D)
	armcc $(INCFLAGS) $(CFLAGS) -c $< -o $@

$(OUT)/bench.iso: $(OUT)/bench.o $(OBJS)
	rm -rf $(OUT)/discbench
	mkdir -p $(OUT)/discbench/cities $(OUT)/discbench/res
	cp -a $(DK)/takeme/. $(OUT)/discbench/
	cp $(CITIES:%=$(REF)/cities/%.cty) $(OUT)/discbench/cities/
	cp $(REF)/res/stri.301 $(OUT)/discbench/res/
	armlink -o $(OUT)/discbench/LaunchMe $(LDFLAGS) $(STARTUP) $(LIBS) \
	  $(OUT)/bench.o $(OUT)/city.o $(CORE:%=$(OUT)/core/%.o) \
	  $(OUT)/softfp.o $(OUT)/norcroft_abi.o \
	  > $(OUT)/linkbench.log 2>&1 || { cat $(OUT)/linkbench.log; exit 1; }
	modbin --name=micropolis-bench --stack=$(STACKSIZE) \
	  $(OUT)/discbench/LaunchMe $(OUT)/discbench/LaunchMe
	3dt pack $(OUT)/discbench -o $@

bench: $(OUT)/bench.iso
	$(MAKE) -C $(UP)/tools/emu
	mkdir -p $(OUT)/sys
	$(UP)/build/emu/oprun --core $(OPERA_CORE) --system $(OUT)/sys \
	  --iso $(OUT)/bench.iso --frames 80000 --wall-timeout 900 \
	  --until 'bench: done' --log $(OUT)/bench.log > $(OUT)/benchrun.out
	grep -o 'bench: .*' $(OUT)/bench.log

clean:
	rm -rf $(OUT)
