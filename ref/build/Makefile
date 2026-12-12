# SPDX-License-Identifier: GPL-3.0-or-later
# Headless reference build of the pinned Micropolis source.
#
# Builds ref/micropolis-activity/src/sim (the upstream SRCS list) and the
# bundled Tcl 6.4 library unmodified, links them with the reviewed
# headless layer in ref/patches/headless/, and produces `refsim`.
#
# Run inside the pinned container:
#   container/run.sh make -C ref/build                 # gcc -O0 (the reference)
#   container/run.sh make -C ref/build CC=clang OPT=-O2  # cross-check builds
#
# Nothing in ref/micropolis-activity is edited. The only changes to
# upstream code are object-level and listed in ref/patches/README.md.

ifeq ($(origin CC),default)
CC := gcc
endif
OPT ?= -O0

ROOT    := $(abspath ../..)
UP      := $(ROOT)/ref/micropolis-activity
SIMDIR  := $(UP)/src/sim
TCLDIR  := $(UP)/src/tcl
PATCHES := $(ROOT)/ref/patches/headless
# SAN=1 adds UBSan with array-bounds checks (diagnostic build only).
SAN ?= 0
ifeq ($(SAN),1)
SANFLAGS := -fsanitize=undefined,bounds -fno-omit-frame-pointer
SANTAG   := -san
endif
OUT     := $(ROOT)/build/ref-$(notdir $(CC))$(OPT)$(SANTAG)

# Pinned flags (CLAUDE.md). gnu89 because upstream uses // comments.
PINNED  := -m32 -fno-pie -msse2 -mfpmath=sse -std=gnu89 -fwrapv -fno-strict-aliasing \
           -ffp-contract=off $(OPT)
# Upstream's own defines (src/sim/makefile) - these change behaviour.
UPDEFS  := -DIS_LINUX -DNO_AIRCRASH
# gcc at -O1 and above reorders global variables. The pinned source reads
# and writes past the end of global arrays (docs/BUG_REGISTER.md BUG-001),
# so the variable layout changes behaviour. Keep source order, as gcc
# -O0 and clang do, so the -O2 cross-check compares code, not layout.
ifeq ($(notdir $(CC)),gcc)
ifneq ($(OPT),-O0)
PINNED  += -fno-toplevel-reorder
endif
endif
PINNED  += $(SANFLAGS)
# Upstream code is compiled exactly as written; its warnings are not ours.
QUIET   := -w
# clang makes `return;` in an implicit-int function an error even under
# -w. Upstream does this throughout; turn the diagnostic off (no codegen
# effect).
ifneq (,$(findstring clang,$(CC)))
QUIET   += -Wno-return-type
endif

SIM_SRCS := sim.c s_alloc.c s_disast.c s_eval.c s_gen.c s_init.c s_msg.c \
  s_power.c s_scan.c s_sim.c s_traf.c s_zone.c s_fileio.c g_setup.c g_ani.c \
  g_bigmap.c g_map.c g_smmaps.c w_stubs.c w_sound.c w_resrc.c w_keys.c \
  w_util.c w_con.c w_eval.c w_budget.c w_graph.c w_date.c w_update.c \
  w_tool.c w_x.c w_tk.c w_sim.c w_editor.c w_map.c w_sprite.c w_piem.c \
  w_inter.c w_cam.c g_cam.c w_net.c rand.c random.c

TCL_SRCS := regexp.c tclassem.c tclbasic.c tclckall.c tclcmdah.c tclcmdil.c \
  tclcmdmz.c tclexpr.c tclget.c tclhash.c tclhist.c tclparse.c tclproc.c \
  tclutil.c tclvar.c panic.c tclenv.c tclglob.c tclunxaz.c tclunxst.c \
  tclunxut.c

HL_SRCS := toolkit_stubs.c tk_events.c driver.c statehash.c
# The test-script parser, shared with the port (strict C89).
HARNESS := $(ROOT)/tests/harness
HN_SRCS := mps.c

SIM_OBJS := $(addprefix $(OUT)/sim/,$(SIM_SRCS:.c=.o))
TCL_OBJS := $(addprefix $(OUT)/tcl/,$(TCL_SRCS:.c=.o))
HL_OBJS  := $(addprefix $(OUT)/hl/,$(HL_SRCS:.c=.o))
HN_OBJS  := $(addprefix $(OUT)/hn/,$(HN_SRCS:.c=.o))

SIM_INC := -I$(SIMDIR)/headers -I$(UP)/src/tcl -I$(UP)/src/tclx/src -I$(UP)/src/tk

# Link-time seams (see ref/patches/README.md):
#   gettimeofday     -> virtual clock
#   RandomlySeedRand -> injected seed replaces the wall clock
WRAPS := -Wl,--wrap=gettimeofday -Wl,--wrap=RandomlySeedRand

.PHONY: all clean
all: $(OUT)/refsim

$(OUT)/refsim: $(SIM_OBJS) $(OUT)/tcl/libtcl.o $(HL_OBJS) $(HN_OBJS)
	$(CC) -m32 -no-pie $(SANFLAGS) $(WRAPS) -o $@ $^ -lm

# main() in sim.c is renamed so the headless driver owns startup.
$(OUT)/sim/sim.o: $(SIMDIR)/sim.c | $(OUT)/sim
	$(CC) $(PINNED) $(UPDEFS) $(QUIET) $(SIM_INC) -Dmain=upstream_main -c $< -o $@

# rand.c keeps its generator state in `static next`. Rename and globalize
# it so the state hash can read it. Code is unchanged.
$(OUT)/sim/rand.o: $(SIMDIR)/rand.c | $(OUT)/sim
	$(CC) $(PINNED) $(UPDEFS) $(QUIET) $(SIM_INC) -c $< -o $@.tmp
	objcopy --redefine-sym next=ref_rand_next --globalize-symbol=ref_rand_next $@.tmp $@
	rm -f $@.tmp

$(OUT)/sim/%.o: $(SIMDIR)/%.c | $(OUT)/sim
	$(CC) $(PINNED) $(UPDEFS) $(QUIET) $(SIM_INC) -c $< -o $@

$(OUT)/tcl/%.o: $(TCLDIR)/%.c | $(OUT)/tcl
	$(CC) $(PINNED) -DIS_LINUX -DTCL_LIBRARY=\"/nonexistent\" $(QUIET) -I$(TCLDIR) -c $< -o $@

# All Tcl objects as one relocatable object. Tcl_Eval is renamed inside
# Tcl to TclRealEval, so only calls from the game reach the logging
# Tcl_Eval in toolkit_stubs.c. Calls inside Tcl stay unlogged.
$(OUT)/tcl/libtcl.o: $(TCL_OBJS)
	ld -m elf_i386 -r -o $@.tmp $^
	objcopy --redefine-sym Tcl_Eval=TclRealEval $@.tmp $@
	rm -f $@.tmp

$(OUT)/hl/%.o: $(PATCHES)/%.c $(PATCHES)/headless.h $(HARNESS)/mps.h | $(OUT)/hl
	$(CC) $(PINNED) $(UPDEFS) $(SIM_INC) -I$(HARNESS) -Wall -c $< -o $@

$(OUT)/hl/statehash.o: $(PATCHES)/statelist.h

$(OUT)/hn/%.o: $(HARNESS)/%.c $(HARNESS)/mps.h | $(OUT)/hn
	$(CC) $(PINNED) -std=c89 -pedantic -Wall -Wextra -Werror -c $< -o $@

$(OUT)/sim $(OUT)/tcl $(OUT)/hl $(OUT)/hn:
	mkdir -p $@

clean:
	rm -rf $(OUT)
