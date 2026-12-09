#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Build the pinned image. The tag names the pinned inputs: the upstream
# reference commit (ref-) and the 3do-devkit commit (dk-). Change it
# whenever the Dockerfile changes what the image contains; -rN counts
# revisions of the image at the same pinned commits (r2 adds takeme/;
# r3 adds the i386 X libraries, Xvfb and bison for the GUI game).
set -e
cd "$(dirname "$0")"
docker build -t micropolis-3do-build:ref-71419f5-dk-e997dc3-r3 .
