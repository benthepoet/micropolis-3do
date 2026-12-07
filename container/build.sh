#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Build the pinned image. The tag names the reference commit.
set -e
cd "$(dirname "$0")"
docker build -t micropolis-3do-build:ref-71419f5 .
