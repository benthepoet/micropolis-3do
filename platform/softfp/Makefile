# SPDX-License-Identifier: GPL-3.0-or-later
# platform/softfp: build and test the soft-float library on the PC.
# Run in the pinned container: container/run.sh make -C platform/softfp test
OUT := ../../build/softfp
# The reference's float flags, so the native side of the test is plain SSE2.
PCFLAGS := -m32 -msse2 -mfpmath=sse -ffp-contract=off -fwrapv -O0
STRICT  := -std=c89 -pedantic -Wall -Wextra -Werror

.PHONY: test clean
test: $(OUT)/sftest
	$(OUT)/sftest $(ITERS)

$(OUT)/sftest: softfp.c softfp.h test/sftest.c | $(OUT)
	gcc $(PCFLAGS) $(STRICT) -o $@ softfp.c test/sftest.c

$(OUT):
	mkdir -p $@

clean:
	rm -rf $(OUT)

# ---- ARM side: Norcroft build run in the ARMulator ----------------------
ARMCFLAGS := -O2 -zpno_check_stack -bigend -za1 -zi4 -fpu none -arch 3 \
             -apcs 3/32/nofp/swst/wide/softfp
# The soft-float entry points take float arguments as single registers,
# as Norcroft's call sites pass them, so they are built /narrow. The
# devkit's /wide would widen float parameters to double.
ABICFLAGS := $(subst /wide/,/narrow/,$(ARMCFLAGS))
ASFLAGS   := -bigend -apcs 3/32/nofp/swst
VECTORS   ?= 3000

.PHONY: arm-test
arm-test: $(OUT)/armtest
	timeout 1800 armsd -Big -PRocessor ARM60 -Exec $(OUT)/armtest

$(OUT)/gen_vectors: test/gen_vectors.c test/kernel.c test/kernel.h | $(OUT)
	gcc $(PCFLAGS) $(STRICT) -o $@ test/gen_vectors.c test/kernel.c

$(OUT)/vectors.inc: $(OUT)/gen_vectors
	$(OUT)/gen_vectors $(VECTORS) > $@

$(OUT)/armtest: $(OUT)/vectors.inc softfp.c norcroft_abi.c test/kernel.c test/armtest.c arm/start.s arm/semihost.s
	armasm $(ASFLAGS) arm/start.s -o $(OUT)/start.o
	armasm $(ASFLAGS) arm/semihost.s -o $(OUT)/semihost.o
	armcc -c $(ARMCFLAGS) softfp.c -o $(OUT)/softfp.o
	armcc -c $(ABICFLAGS) norcroft_abi.c -o $(OUT)/norcroft_abi.o
	armcc -c $(ARMCFLAGS) test/kernel.c -o $(OUT)/kernel.o
	armcc -c $(ARMCFLAGS) -I$(OUT) test/armtest.c -o $(OUT)/armtest.o
	armlink -aif -o $@ $(OUT)/start.o $(OUT)/semihost.o $(OUT)/armtest.o \
	  $(OUT)/kernel.o $(OUT)/norcroft_abi.o $(OUT)/softfp.o

# ---- helper completeness: every helper the M0a probe objects reference --
.PHONY: check-helpers
check-helpers: $(OUT)/armtest
	../../spike/norcroft/probe.sh > /dev/null
	./check_helpers.sh $(OUT)/norcroft_abi.o ../../build/norcroft-probe/*.o

# ---- the PC test must catch planted bugs ---------------------------------
.PHONY: mutation-test
mutation-test: | $(OUT)
	./test/mutation_test.sh $(OUT)
