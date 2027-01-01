# SPDX-License-Identifier: GPL-3.0-or-later
# The game's disc (README.md). In the pinned image:
#   container/run.sh make -C platform/play          # build/play/micropolis-play.iso
#   container/run.sh make -C platform/play check    # in Opera, against the original
HERE := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
UP   := $(abspath $(HERE)/../..)
OUT  := $(UP)/build/play
GEN  := $(OUT)/gen
DISC := $(OUT)/disc
REF  := $(UP)/ref/micropolis-activity
TOOLS := $(UP)/tools/m1
ISO  := $(OUT)/micropolis-play.iso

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
STACKSIZE := 32768

# The state hash (platform/runner) is only for the check, but it is on the
# disc the player gets too, so that both are the same program.
SRCS := $(wildcard $(UP)/core/*.c $(UP)/platform/game/*.c) \
        $(UP)/platform/runner/statehash.c \
        $(addprefix $(UP)/platform/video/,mapview.c zoomview.c citymap.c overlay.c spriteview.c cursorview.c chalk.c chalkview.c bars.c text.c hud.c toolview.c startview.c panels.c menuview.c anim.c) \
        $(UP)/platform/input/cursor.c \
        $(addprefix $(HERE)/,main.c begin.c menu.c live.c host.c pace.c replay.c)
OBJS := $(patsubst $(UP)/%.c,$(OUT)/%.o,$(SRCS)) \
        $(OUT)/softfp.o $(OUT)/norcroft_abi.o
HDRS := $(wildcard $(UP)/core/*.h $(UP)/platform/game/*.h $(UP)/platform/video/*.h \
          $(UP)/platform/input/*.h $(UP)/platform/runner/*.h $(HERE)/*.h) $(UP)/ref/patches/headless/statelist.h
SOFTFP := $(UP)/platform/softfp

.PHONY: all check clean
all: $(ISO)

$(GEN)/tiles.4bpp $(GEN)/tiles.plut &: $(TOOLS)/tiles4.py
	python3 $(TOOLS)/tiles4.py $(REF)/images/tiles.xpm $(GEN)

$(GEN)/sprites.4bpp $(GEN)/sprites.plut $(GEN)/sprites.h &: $(TOOLS)/sprites4.py
	python3 $(TOOLS)/sprites4.py $(REF)/images $(GEN)

# The zoomed-out view's, at half the size.
$(GEN)/tiles8.4bpp $(GEN)/sprites8.4bpp &: $(TOOLS)/small.py $(TOOLS)/render.py $(GEN)/tiles.4bpp $(GEN)/tiles.plut $(GEN)/sprites.4bpp $(GEN)/sprites.plut $(GEN)/sprites.h
	python3 $(TOOLS)/small.py $(GEN)

# The city map's.
$(GEN)/tiles2.lr16: $(TOOLS)/mini.py $(GEN)/tiles.4bpp $(GEN)/tiles.plut
	python3 $(TOOLS)/mini.py $(GEN)

$(GEN)/mapside.4bpp $(GEN)/mapside.plut $(GEN)/maptitle.1bpp &: $(UP)/tools/ui/mapside.py $(UP)/tools/ui/mockups.py $(UP)/tools/ui/font.py
	python3 $(UP)/tools/ui/mapside.py $(REF) $(GEN)

$(GEN)/hud.font: $(UP)/tools/ui/hudfont.py $(UP)/tools/ui/font.py
	python3 $(UP)/tools/ui/hudfont.py $(GEN)

# The tools' screen's icons.
$(GEN)/tools.icons $(GEN)/tools.plut $(GEN)/toolart.h &: $(UP)/tools/ui/toolart.py $(UP)/tools/ui/mockups.py $(UP)/tools/ui/font.py
	python3 $(UP)/tools/ui/toolart.py $(REF) $(GEN)

# The title, the Start screen, its list of cities and the briefings.
PICS := $(addsuffix .pic,title start load1 load2 won lost $(addprefix brief,1 2 3 4 5 6 7 8))
$(addprefix $(GEN)/,$(PICS)) $(GEN)/startart.h &: $(UP)/tools/ui/startart.py $(UP)/tools/ui/mockups.py $(UP)/tools/ui/font.py
	python3 $(UP)/tools/ui/startart.py $(REF) $(GEN)

# The state hash reads the generator's state by this name (platform/runner).
$(OUT)/core/rand.o: EXTRA := -Dstatic= -Dnext=ref_rand_next
# The SDK has no fprintf (host.c).
$(OUT)/platform/runner/statehash.o: EXTRA := -Dfprintf=host_no_dump
# The other discs with these have no overlays and no bars.
$(OUT)/platform/video/mapview.o: EXTRA := -DMV_OVERLAYS -DMV_BARS
$(addprefix $(OUT)/platform/video/,zoomview.o spriteview.o cursorview.o chalkview.o bars.o text.o hud.o toolview.o startview.o panels.o menuview.o) $(addprefix $(OUT)/platform/play/,main.o begin.o menu.o): EXTRA := -DMV_BARS
$(OUT)/%.o: $(UP)/%.c $(HDRS) $(GEN)/sprites.h $(GEN)/toolart.h $(GEN)/startart.h $(HERE)/Makefile
	@mkdir -p $(@D)
	armcc $(INCFLAGS) $(CFLAGS) $(EXTRA) -c $< -o $@

$(OUT)/softfp.o: $(SOFTFP)/softfp.c $(SOFTFP)/softfp.h
	@mkdir -p $(@D)
	armcc $(CFLAGS) -c $< -o $@

# Its helpers take floats as Norcroft's call sites pass them, so they are
# built /narrow (docs/M0A_SOFTFLOAT.md).
$(OUT)/norcroft_abi.o: $(SOFTFP)/norcroft_abi.c $(SOFTFP)/softfp.h
	@mkdir -p $(@D)
	armcc $(subst /wide/,/narrow/,$(CFLAGS)) -c $< -o $@

ART := $(addprefix $(GEN)/,tiles.4bpp tiles.plut tiles8.4bpp sprites.4bpp sprites.plut sprites8.4bpp tiles2.lr16 mapside.4bpp mapside.plut maptitle.1bpp hud.font tools.icons tools.plut $(PICS))
$(ISO): $(OBJS) $(ART)
	rm -rf $(DISC)
	mkdir -p $(DISC)/m1 $(DISC)/ref/micropolis-activity/cities $(DISC)/ref/micropolis-activity/res
	cp -a $(DK)/takeme/. $(DISC)/
	cp $(ART) $(DISC)/m1/
	cp $(REF)/res/stri.* $(REF)/res/snro.* $(DISC)/ref/micropolis-activity/res/
	cp $(REF)/cities/*.cty $(DISC)/ref/micropolis-activity/cities/
	armlink -o $(DISC)/LaunchMe $(LDFLAGS) $(STARTUP) $(LIBS) $(OBJS) \
	  > $(OUT)/link.log 2>&1 || { cat $(OUT)/link.log; exit 1; }
	modbin --name=micropolis --stack=$(STACKSIZE) $(DISC)/LaunchMe $(DISC)/LaunchMe
	3dt pack $(DISC) -o $@

# The pacing and the game's side build as strict C89 on the PC too.
PCFLAGS := -m32 -std=c89 -pedantic -fwrapv -fno-strict-aliasing \
  -ffp-contract=off -O0 -Wall -Wextra -Werror
$(OUT)/pacetest: $(HERE)/pacetest.c $(HERE)/pace.c $(HERE)/pace.h $(HERE)/live.c $(HDRS)
	@mkdir -p $(@D)
	gcc $(PCFLAGS) -c $(HERE)/live.c -o $(OUT)/live-pc.o
	gcc $(PCFLAGS) $(HERE)/pacetest.c $(HERE)/pace.c -o $@

# The game's side whole, with the script runner's files and memory, for
# button presses (inputcheck.py).
INPUT_SRCS := $(wildcard $(UP)/core/*.c $(UP)/platform/game/*.c) \
  $(UP)/platform/runner/statehash.c $(UP)/platform/runner/host.c \
  $(UP)/platform/video/chalk.c $(UP)/platform/input/cursor.c $(addprefix $(HERE)/,live.c replay.c inputtest.c)
INPUT_OBJS := $(patsubst $(UP)/%.c,$(OUT)/pc/%.o,$(INPUT_SRCS))
$(OUT)/pc/core/rand.o: PCEXTRA := -Dstatic= -Dnext=ref_rand_next
$(OUT)/pc/%.o: $(UP)/%.c $(HDRS)
	@mkdir -p $(@D)
	gcc $(PCFLAGS) -msse2 -mfpmath=sse -Wno-maybe-uninitialized $(PCEXTRA) -c $< -o $@
$(OUT)/inputtest: $(INPUT_OBJS)
	gcc -m32 $^ -o $@
# The same with room for 4 strokes of chalk.
FEW := live.c inputtest.c
$(OUT)/inputtest-few: $(INPUT_OBJS) $(addprefix $(HERE)/,$(FEW))
	gcc $(PCFLAGS) -msse2 -mfpmath=sse -DCK_STROKES=4 $(addprefix $(HERE)/,$(FEW)) \
	  $(UP)/platform/video/chalk.c \
	  $(filter-out %/live.o %/inputtest.o %/chalk.o,$(INPUT_OBJS)) -o $@

# Both views against looking up every tile afresh.
$(OUT)/zoomtest: $(HERE)/zoomtest.c $(HERE)/pcstub/graphics.h $(UP)/platform/video/zoomview.c $(UP)/platform/video/mapview.c $(UP)/platform/video/anim.c $(UP)/platform/video/overlay.c $(UP)/platform/video/bars.c $(HDRS)
	@mkdir -p $(@D)
	gcc $(PCFLAGS) -O2 -DMV_BARS -DMV_OVERLAYS -I$(HERE)/pcstub $(HERE)/zoomtest.c $(UP)/platform/video/zoomview.c $(UP)/platform/video/mapview.c $(UP)/platform/video/anim.c $(UP)/platform/video/overlay.c $(UP)/platform/video/bars.c -o $@

# The chalk's lines, pixel by pixel.
CHALK_SRCS := $(HERE)/chalktest.c $(addprefix $(UP)/platform/video/,chalkview.c chalk.c bars.c)
$(OUT)/chalktest: $(CHALK_SRCS) $(HERE)/pcstub/graphics.h $(HDRS)
	@mkdir -p $(@D)
	gcc $(PCFLAGS) -O2 -DMV_BARS -DMV_OVERLAYS -I$(HERE)/pcstub $(CHALK_SRCS) -o $@

# The screens before a game, with the two tasks at once.
$(OUT)/begintest: $(HERE)/begintest.c $(HERE)/begin.c $(wildcard $(HERE)/pcstub/*.h) $(HDRS) $(GEN)/startart.h
	@mkdir -p $(@D)
	gcc $(PCFLAGS) -O2 -DMV_BARS -I$(HERE)/pcstub -I$(GEN) $(HERE)/begintest.c $(HERE)/begin.c -o $@

# The menu, with a city that takes its time.
$(OUT)/menutest: $(HERE)/menutest.c $(HERE)/menu.c $(wildcard $(HERE)/pcstub/*.h) $(HDRS)
	@mkdir -p $(@D)
	gcc $(PCFLAGS) -I$(HERE)/pcstub $(HERE)/menutest.c $(HERE)/menu.c -o $@

# The controller with a city that can't always take a request.
$(OUT)/cursortest: $(HERE)/cursortest.c $(UP)/platform/input/cursor.c $(HDRS)
	@mkdir -p $(@D)
	gcc $(PCFLAGS) $(HERE)/cursortest.c $(UP)/platform/input/cursor.c -o $@

$(OUT)/overlaytest: $(HERE)/overlaytest.c $(UP)/platform/video/overlay.c $(UP)/platform/video/overlay.h
	@mkdir -p $(@D)
	gcc $(PCFLAGS) $(HERE)/overlaytest.c $(UP)/platform/video/overlay.c -o $@

OPERA_CORE ?= /opt/opera/opera_libretro.so
check: $(ISO) $(OUT)/pacetest $(OUT)/zoomtest $(OUT)/chalktest $(OUT)/overlaytest $(OUT)/inputtest $(OUT)/inputtest-few $(OUT)/cursortest $(OUT)/begintest $(OUT)/menutest
	$(OUT)/pacetest
	$(OUT)/cursortest
	$(OUT)/begintest
	$(OUT)/menutest
	$(OUT)/zoomtest
	$(OUT)/chalktest
	$(OUT)/overlaytest > $(OUT)/overlays.txt
	python3 $(TOOLS)/overlays.py $(REF) < $(OUT)/overlays.txt
	$(MAKE) -s -C $(UP)/tools/emu
	$(MAKE) -s -C $(UP)/ref/build CC=gcc OPT=-O0
	cd $(UP) && python3 $(HERE)/inputcheck.py
	cd $(UP) && python3 $(HERE)/playcheck.py $(OPERA_CORE)

clean:
	rm -rf $(OUT)
