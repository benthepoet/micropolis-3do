# SPDX-License-Identifier: GPL-3.0-or-later
# M0a: build the headless reference (refsim) with Norcroft for the
# ARMulator.
#
# The same sources as ref/build/Makefile: the pinned upstream sim files
# and Tcl 6.4, unmodified, and the reviewed headless layer from
# ref/patches/headless/, compiled with the devkit's release flags. The
# runtime in rt/ replaces the C library; platform/softfp supplies the
# floating-point helpers. The image runs in armsd as an ARM60 in
# big-endian mode.
#
# Run in the pinned container:
#   container/run.sh make -C spike/armrefsim
#   container/run.sh spike/armrefsim/compare.sh

ROOT    := $(abspath ../..)
UP      := $(ROOT)/ref/micropolis-activity
SIMDIR  := $(UP)/src/sim
TCLDIR  := $(UP)/src/tcl
PATCHES := $(ROOT)/ref/patches/headless
SOFTFP  := $(ROOT)/platform/softfp
HERE    := $(ROOT)/spike/armrefsim
OUT     := $(ROOT)/build/armrefsim

# The devkit's release flags, as in spike/norcroft/probe.sh.
ARMCFLAGS := -O2 -zpno_check_stack -bigend -za1 -zi4 -fpu none -arch 3 \
             -apcs 3/32/nofp/swst/wide/softfp
# The soft-float entry points are built /narrow (platform/softfp/Makefile).
ABICFLAGS := $(subst /wide/,/narrow/,$(ARMCFLAGS))
ASFLAGS   := -bigend -apcs 3/32/nofp/swst
UPDEFS    := -DIS_LINUX -DNO_AIRCRASH
# Upstream code is compiled as written; its warnings are not ours.
QUIET     := -W

# The image's X11 headers, through a directory holding only them, so no
# other host header can be picked up.
XINC    := $(OUT)/xinc
SIM_INC := -I$(HERE)/posix -I$(XINC) -I$(SIMDIR)/headers -I$(UP)/src/tcl \
           -I$(UP)/src/tclx/src -I$(UP)/src/tk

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
RT_C    := rt_core.c rt_string.c rt_malloc.c rt_stdio.c rt_stdlib.c rt_posix.c
RT_S    := rt_arm.s rt_ctype.s

SIM_OBJS := $(addprefix $(OUT)/sim/,$(SIM_SRCS:.c=.o))
TCL_OBJS := $(addprefix $(OUT)/tcl/,$(TCL_SRCS:.c=.o))
HL_OBJS  := $(addprefix $(OUT)/hl/,$(HL_SRCS:.c=.o))
RT_OBJS  := $(addprefix $(OUT)/rt/,$(RT_S:.s=.o) $(RT_C:.c=.o))
FP_OBJS  := $(OUT)/fp/softfp.o $(OUT)/fp/norcroft_abi.o

.PHONY: all clean
all: $(OUT)/refsim.aif

# BUG-001 layout pad (docs/M0A_ARMULATOR.md). VoteProblems increments
# ProblemVotes[10]. In the gcc reference that is ProblemOrder[0], which
# DoProblems overwrites. Norcroft puts ProblemOrder elsewhere, so the
# write lands in the next object's zero-initialised data (LastMessage in
# s_msg.o). A pad object linked straight after s_eval.o takes the write
# instead, as ProblemOrder[0] does in the reference. The read side,
# ProblemTable[10], is ProblemTaken[0] under both compilers. After
# linking, the check below confirms the pad is at ProblemVotes + 20.
LINK_OBJS := $(RT_OBJS) \
  $(patsubst %/s_eval.o,%/s_eval.o $(OUT)/rt/bug001_pad.o,$(SIM_OBJS)) \
  $(TCL_OBJS) $(HL_OBJS) $(FP_OBJS)

# rt_arm.o comes first: it holds the ENTRY.
$(OUT)/refsim.aif: $(LINK_OBJS)
	armlink -aif -o $@ -symbols $(OUT)/refsim.sym $^ > $(OUT)/link.log 2>&1 || { cat $(OUT)/link.log; exit 1; }
	@grep -v 'aif output file format will not be supported' $(OUT)/link.log || true
	@pv=$$(awk '$$1=="ProblemVotes"{print $$2}' $(OUT)/refsim.sym); \
	 pad=$$(awk '$$1=="bug001_pad"{print $$2}' $(OUT)/refsim.sym); \
	 if [ $$((0x$$pv + 20)) -ne $$((0x$$pad)) ]; then \
	   echo "BUG-001 pad misplaced: ProblemVotes=$$pv bug001_pad=$$pad"; rm -f $@; exit 1; fi

# ---- build-level seams: the gcc reference's, in Norcroft's terms -------
# (spike/armrefsim/README.md lists each against ref/patches/README.md)

# main() in sim.c is renamed so the headless driver owns startup.
$(OUT)/sim/sim.o: $(SIMDIR)/sim.c | $(OUT)/sim $(XINC)
	armcc $(ARMCFLAGS) $(UPDEFS) $(QUIET) $(SIM_INC) $(SEEDWRAP) -Dmain=upstream_main -c $< -o $@

# rand.c's `static next` is exposed to the state hash as ref_rand_next.
# The gcc build renames the symbol with objcopy; armlink can't, so the
# name and linkage change at compile time. `static` appears once in
# rand.c; the symbol check after compiling confirms nothing else moved.
$(OUT)/sim/rand.o: $(SIMDIR)/rand.c | $(OUT)/sim $(XINC)
	armcc $(ARMCFLAGS) $(UPDEFS) $(QUIET) $(SIM_INC) $(SEEDWRAP) \
	  -Dstatic= -Dnext=ref_rand_next -c $< -o $@

# s_sim.c defines RandomlySeedRand. Its callers (s_gen.c, s_init.c) call
# the seed seam instead, as --wrap does for the gcc build.
$(OUT)/sim/s_sim.o: $(SIMDIR)/s_sim.c | $(OUT)/sim $(XINC)
	armcc $(ARMCFLAGS) $(UPDEFS) $(QUIET) $(SIM_INC) -c $< -o $@

# w_tk.c:665 calls StartMicropolisTimer(NULL), but the function is
# defined above it with no parameters. gcc accepts the extra argument;
# Norcroft rejects it ("wrong number of parameters"). The function never
# reads an argument, so a copy with the NULL removed is compiled. The
# sed must change exactly one line.
$(OUT)/sim/w_tk.c: $(SIMDIR)/w_tk.c | $(OUT)/sim
	sed 's/^    StartMicropolisTimer(NULL);$$/    StartMicropolisTimer();/' $< > $@
	test "$$(diff $< $@ | grep -c '^[<>]')" = 2

$(OUT)/sim/w_tk.o: $(OUT)/sim/w_tk.c | $(XINC)
	armcc $(ARMCFLAGS) $(UPDEFS) $(QUIET) $(SIM_INC) $(SEEDWRAP) -c $< -o $@

SEEDWRAP := -DRandomlySeedRand=__wrap_RandomlySeedRand

$(OUT)/sim/%.o: $(SIMDIR)/%.c | $(OUT)/sim $(XINC)
	armcc $(ARMCFLAGS) $(UPDEFS) $(QUIET) $(SIM_INC) $(SEEDWRAP) -c $< -o $@

# Tcl_Eval is renamed inside Tcl to TclRealEval, so only calls from the
# game reach the logging Tcl_Eval in tk_events.c (objcopy in the gcc
# build).
$(OUT)/tcl/%.o: $(TCLDIR)/%.c | $(OUT)/tcl
	armcc $(ARMCFLAGS) -DIS_LINUX -DTCL_LIBRARY=\"/nonexistent\" $(QUIET) \
	  -I$(HERE)/posix -I$(TCLDIR) -DTcl_Eval=TclRealEval -c $< -o $@

$(OUT)/hl/%.o: $(PATCHES)/%.c | $(OUT)/hl $(XINC)
	armcc $(ARMCFLAGS) $(UPDEFS) $(SIM_INC) -c $< -o $@ 2> $@.log || { cat $@.log; exit 1; }

$(OUT)/rt/%.o: $(HERE)/rt/%.c $(HERE)/rt/rt.h | $(OUT)/rt
	armcc $(ARMCFLAGS) -I$(HERE)/posix -c $< -o $@

$(OUT)/rt/%.o: $(HERE)/rt/%.s | $(OUT)/rt
	armasm $(ASFLAGS) $< -o $@

$(OUT)/fp/softfp.o: $(SOFTFP)/softfp.c $(SOFTFP)/softfp.h | $(OUT)/fp
	armcc $(ARMCFLAGS) -c $< -o $@

$(OUT)/fp/norcroft_abi.o: $(SOFTFP)/norcroft_abi.c $(SOFTFP)/softfp.h | $(OUT)/fp
	armcc $(ABICFLAGS) -c $< -o $@

$(XINC):
	mkdir -p $@
	ln -sfn /usr/include/X11 $@/X11

$(OUT)/sim $(OUT)/tcl $(OUT)/hl $(OUT)/rt $(OUT)/fp:
	mkdir -p $@

clean:
	rm -rf $(OUT)

# ---- runtime test: the same program on glibc and on rt/ ----------------
.PHONY: rt-test
rt-test: $(OUT)/rttest.aif $(OUT)/rttest.gcc
	$(OUT)/rttest.gcc > $(OUT)/rttest.expected
	armsd -Big -PRocessor ARM60 -Exec $(OUT)/rttest.aif \
	  --rt-stdout=$(OUT)/rttest.got > $(OUT)/rttest.console 2>&1
	grep -q '^rt: exit 0$$' $(OUT)/rttest.console
	cmp $(OUT)/rttest.expected $(OUT)/rttest.got
	@echo "rt-test: identical to glibc ($$(wc -l < $(OUT)/rttest.got) lines)"

$(OUT)/rttest.gcc: $(HERE)/rt/test/rttest.c | $(OUT)/rt
	gcc -m32 -std=c89 -pedantic -Wall -O0 -o $@ $<

$(OUT)/rt/rttest.o: $(HERE)/rt/test/rttest.c | $(OUT)/rt
	armcc $(ARMCFLAGS) -I$(HERE)/posix -c $< -o $@

$(OUT)/rt/rttest_clock.o: $(HERE)/rt/test/rttest_clock.c | $(OUT)/rt
	armcc $(ARMCFLAGS) -I$(HERE)/posix -c $< -o $@

$(OUT)/rttest.aif: $(RT_OBJS) $(OUT)/rt/rttest.o $(OUT)/rt/rttest_clock.o
	armlink -aif -o $@ $^ > $(OUT)/rttest.link.log 2>&1 || { cat $(OUT)/rttest.link.log; exit 1; }
