# SPDX-License-Identifier: GPL-3.0-or-later
# Unit test for the test-script parser. Run in the pinned container:
#   container/run.sh make -C tests/harness test
ROOT := $(abspath ../..)
OUT  := $(ROOT)/build/harness
CFLAGS := -std=c89 -pedantic -Wall -Wextra -Werror -O0

# Twice: native, and -m32, where unsigned long is 32 bits as on the 3DO.
.PHONY: test
test: $(OUT)/mps_test $(OUT)/mps_test32
	$(OUT)/mps_test
	$(OUT)/mps_test32

$(OUT)/mps_test: mps_test.c mps.c mps.h | $(OUT)
	$(CC) $(CFLAGS) -o $@ mps_test.c mps.c

$(OUT)/mps_test32: mps_test.c mps.c mps.h | $(OUT)
	$(CC) $(CFLAGS) -m32 -o $@ mps_test.c mps.c

$(OUT):
	mkdir -p $@
