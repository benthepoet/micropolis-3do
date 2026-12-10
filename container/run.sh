#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Run a command in the pinned image with the repo mounted at /work.
# Usage: container/run.sh make -C ref/build
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
exec docker run --rm -u "$(id -u):$(id -g)" -v "$ROOT:/work" -w /work \
  micropolis-3do-build:ref-71419f5-dk-e997dc3-r3 "$@"
