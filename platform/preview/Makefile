# SPDX-License-Identifier: GPL-3.0-or-later
# The preview disc: a running city (README.md). In the pinned image:
#   container/run.sh make -C platform/preview          # the disc
#   container/run.sh make -C platform/preview check    # in Opera
#   container/run.sh make -C platform/preview bench    # times the core
#   container/run.sh make -C platform/preview loadtest # 16-bit load discs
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
OBJS := $(OUT)/city.o $(OUT)/mapview.o $(OUT)/anim.o $(CORE:%=$(OUT)/core/%.o)
PCFLAGS := -m32 -std=c89 -pedantic -fwrapv -fno-strict-aliasing \
  -ffp-contract=off -O0 -Wall -Wextra -Werror

.PHONY: all check bench loadtest clean
all: $(ISO)

$(GEN)/tiles.4bpp $(GEN)/tiles.plut &: $(TOOLS)/tiles4.py
	python3 $(TOOLS)/tiles4.py $(REF)/images/tiles.xpm $(GEN)

$(OUT)/core/%.o: $(UP)/core/%.c $(wildcard $(UP)/core/*.h)
	@mkdir -p $(@D)
	armcc $(CFLAGS) -c $< -o $@

$(OUT)/city.o: $(HERE)/city.c $(HERE)/city.h $(wildcard $(UP)/core/*.h)
	@mkdir -p $(@D)
	armcc $(CFLAGS) -c $< -o $@

$(OUT)/mapview.o: $(VIDEO)/mapview.c $(VIDEO)/mapview.h $(VIDEO)/anim.h
	@mkdir -p $(@D)
	armcc $(INCFLAGS) $(CFLAGS) -c $< -o $@

$(OUT)/anim.o: $(VIDEO)/anim.c $(VIDEO)/anim.h
	@mkdir -p $(@D)
	armcc $(CFLAGS) -c $< -o $@

$(OUT)/main-%.o: $(HERE)/main.c $(HERE)/city.h $(VIDEO)/mapview.h $(VIDEO)/anim.h
	@mkdir -p $(@D)
	armcc $(INCFLAGS) -I$(HERE) $(CFLAGS) $(MAINFLAGS) -DSTOP_AFTER=$* -c $< -o $@

.SECONDARY:
# One disc for play (0), one that stops for the check.
$(OUT)/stop%.iso: $(OUT)/main-%.o $(OBJS) $(GEN)/tiles.4bpp $(GEN)/tiles.plut
	rm -rf $(OUT)/disc$*
	mkdir -p $(OUT)/disc$*/m1 $(OUT)/disc$*/cities
	cp -a $(DK)/takeme/. $(OUT)/disc$*/
	cp $(GEN)/tiles.4bpp $(GEN)/tiles.plut $(OUT)/disc$*/m1/
	cp $(CITIES:%=$(REF)/cities/%.cty) $(OUT)/disc$*/cities/
	armlink -o $(OUT)/disc$*/LaunchMe $(LDFLAGS) $(STARTUP) $(LIBS) \
	  $(OUT)/main-$*.o $(OBJS) > $(OUT)/link$*.log 2>&1 || { cat $(OUT)/link$*.log; exit 1; }
	modbin --name=micropolis-preview --stack=$(STACKSIZE) \
	  $(OUT)/disc$*/LaunchMe $(OUT)/disc$*/LaunchMe
	3dt pack $(OUT)/disc$* -o $@

$(ISO): $(OUT)/stop0.iso
	cp $< $@

$(OUT)/pc: $(HERE)/pc.c $(HERE)/city.c $(HERE)/city.h $(VIDEO)/anim.c $(VIDEO)/anim.h $(wildcard $(UP)/core/*.[ch])
	@mkdir -p $(@D)
	gcc $(PCFLAGS) $(HERE)/pc.c $(HERE)/city.c $(VIDEO)/anim.c $(UP)/core/*.c -o $@

# The same program on the original's functions instead of the port's.
R := $(UP)/build/ref-gcc-O0
.PHONY: FORCE
$(R)/refsim: FORCE
	$(MAKE) -C $(UP)/ref/build CC=gcc OPT=-O0

$(OUT)/original: $(HERE)/pc.c $(HERE)/city.c $(HERE)/city.h $(VIDEO)/anim.c $(VIDEO)/anim.h $(R)/refsim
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
$(OUT)/animtest: $(HERE)/animtest.c $(VIDEO)/anim.c $(VIDEO)/anim.h $(wildcard $(UP)/core/*.[ch])
	@mkdir -p $(@D)
	gcc $(PCFLAGS) $(HERE)/animtest.c $(VIDEO)/anim.c $(UP)/core/*.c -o $@

$(OUT)/layout: $(HERE)/layout.c $(HERE)/city.c $(HERE)/city.h $(VIDEO)/anim.c $(VIDEO)/anim.h $(wildcard $(UP)/core/*.[ch])
	@mkdir -p $(@D)
	gcc $(PCFLAGS) $(HERE)/layout.c $(HERE)/city.c $(VIDEO)/anim.c $(UP)/core/*.c -o $@

check: $(OUT)/stop$(STOP).iso $(OUT)/pc $(OUT)/original $(OUT)/animtest $(OUT)/layout
	$(OUT)/animtest
	$(OUT)/layout 20000 $(REF)/cities/*.cty $(REF)/res/snro.*
	$(MAKE) -C $(UP)/tools/emu
	sh $(HERE)/check.sh $(UP) $(OUT) $(OPERA_CORE) $(STOP) "$(CITIES)"

# The core's speed, with nothing drawn (bench.c).
$(OUT)/bench.o: $(HERE)/bench.c $(HERE)/benchmem.h $(HERE)/city.h $(wildcard $(UP)/core/*.h)
	@mkdir -p $(@D)
	armcc $(INCFLAGS) $(CFLAGS) -c $< -o $@

$(OUT)/benchmem.o: $(HERE)/benchmem.c $(HERE)/benchmem.h
	@mkdir -p $(@D)
	armcc $(INCFLAGS) $(CFLAGS) -c $< -o $@

$(OUT)/bench.iso: $(OUT)/bench.o $(OUT)/benchmem.o $(OBJS)
	rm -rf $(OUT)/discbench
	mkdir -p $(OUT)/discbench/cities
	cp -a $(DK)/takeme/. $(OUT)/discbench/
	cp $(CITIES:%=$(REF)/cities/%.cty) $(OUT)/discbench/cities/
	armlink -o $(OUT)/discbench/LaunchMe $(LDFLAGS) $(STARTUP) $(LIBS) \
	  $(OUT)/bench.o $(OUT)/benchmem.o $(OUT)/city.o $(CORE:%=$(OUT)/core/%.o) \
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

# Two discs: the core with 16-bit values loaded by one instruction
# (loadtest-one.iso), and as now (loadtest-now.iso). loadtest.c says why.
LT_STEPS := 1280
LT_CITIES := kobe yokohama deadwood
LT_one := -za0
LT_now := -za1
LT_FLAG_one := 1
LT_FLAG_now := 0

$(OUT)/loadpc: $(HERE)/loadpc.c $(HERE)/city.c $(HERE)/city.h $(wildcard $(UP)/core/*.[ch])
	@mkdir -p $(@D)
	gcc $(PCFLAGS) $(HERE)/loadpc.c $(HERE)/city.c $(UP)/core/*.c -o $@

$(OUT)/loadtest.h: $(OUT)/loadpc
	$(OUT)/loadpc $(LT_STEPS) $(REF)/cities $(LT_CITIES) > $@.new
	mv $@.new $@

$(OUT)/loadtest-%.iso: $(HERE)/loadtest.c $(OUT)/loadtest.h $(OUT)/benchmem.o $(HERE)/city.c $(wildcard $(UP)/core/*.[ch])
	rm -rf $(OUT)/disclt-$* $(OUT)/lt-$*
	mkdir -p $(OUT)/disclt-$*/cities $(OUT)/lt-$*
	for f in $(CORE); do \
	  armcc $(CFLAGS) $(LT_$*) -c $(UP)/core/$$f.c -o $(OUT)/lt-$*/$$f.o || exit 1; done
	armcc $(CFLAGS) $(LT_$*) -c $(HERE)/city.c -o $(OUT)/lt-$*/city.o
	armcc $(INCFLAGS) -I$(OUT) $(CFLAGS) -DONE_LOAD=$(LT_FLAG_$*) \
	  -c $(HERE)/loadtest.c -o $(OUT)/lt-$*/loadtest.o
	cp -a $(DK)/takeme/. $(OUT)/disclt-$*/
	cp $(LT_CITIES:%=$(REF)/cities/%.cty) $(OUT)/disclt-$*/cities/
	armlink -o $(OUT)/disclt-$*/LaunchMe $(LDFLAGS) $(STARTUP) $(LIBS) \
	  $(OUT)/lt-$*/loadtest.o $(OUT)/benchmem.o $(OUT)/lt-$*/city.o \
	  $(CORE:%=$(OUT)/lt-$*/%.o) > $(OUT)/linklt-$*.log 2>&1 || { cat $(OUT)/linklt-$*.log; exit 1; }
	modbin --name=micropolis-loadtest --stack=$(STACKSIZE) \
	  $(OUT)/disclt-$*/LaunchMe $(OUT)/disclt-$*/LaunchMe
	3dt pack $(OUT)/disclt-$* -o $@

loadtest: $(OUT)/loadtest-one.iso $(OUT)/loadtest-now.iso
	$(MAKE) -C $(UP)/tools/emu
	mkdir -p $(OUT)/sys
	for d in one now; do \
	  $(UP)/build/emu/oprun --core $(OPERA_CORE) --system $(OUT)/sys \
	    --iso $(OUT)/loadtest-$$d.iso --frames 40000 --wall-timeout 900 \
	    --until 'loadtest: Finished' --log $(OUT)/loadtest-$$d.log \
	    --last-shot $(OUT)/loadtest-$$d.rgb555 > $(OUT)/ltrun.out || exit 1; \
	  grep -o 'loadtest: .*' $(OUT)/loadtest-$$d.log; \
	  grep -q 'Finished: ALL MATCH' $(OUT)/loadtest-$$d.log || exit 1; done

clean:
	rm -rf $(OUT)
