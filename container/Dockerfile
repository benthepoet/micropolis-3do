# SPDX-License-Identifier: GPL-3.0-or-later
# Pinned build environment for the Micropolis 3DO port.
# Every build (reference, port, ISO) runs inside this image.
# Base image is pinned by digest; packages come from a fixed
# snapshot.debian.org timestamp so rebuilding the image gives the
# same tool versions.
#
# The i386 X libraries, Xvfb and bison build and run the original GUI
# game for the M0a pace measurement (spike/guipace), on a virtual
# display; nothing in the port links X.
FROM debian:bookworm-20251208@sha256:7e5bc0e499a8d50cb1e32287944a90b9ec8fd7d500673e75daff3f52882f5798

ARG SNAPSHOT=20251208T000000Z

RUN rm -f /etc/apt/sources.list.d/debian.sources \
 && printf '%s\n' \
    "deb [check-valid-until=no] http://snapshot.debian.org/archive/debian/${SNAPSHOT} bookworm main" \
    "deb [check-valid-until=no] http://snapshot.debian.org/archive/debian/${SNAPSHOT} bookworm-updates main" \
    "deb [check-valid-until=no] http://snapshot.debian.org/archive/debian-security/${SNAPSHOT} bookworm-security main" \
    > /etc/apt/sources.list \
 && dpkg --add-architecture i386 \
 && apt-get update \
 && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      gcc-12 gcc-12-multilib gcc-multilib libc6-dev-i386 \
      clang-14 \
      make patch diffutils python3 ca-certificates git \
      libx11-dev libxext-dev libxpm-dev \
      libx11-dev:i386 libxext-dev:i386 libxpm-dev:i386 xvfb xauth bison \
      universal-ctags valgrind libc6-dbg:i386 \
 && ln -s /usr/bin/gcc-12 /usr/local/bin/gcc \
 && ln -s /usr/bin/clang-14 /usr/local/bin/clang \
 && rm -rf /var/lib/apt/lists/*

# 3DO toolchain: trapexit's 3do-devkit at a pinned commit. It provides
# Norcroft ARM C 4.91 (SDT 2.51) as native Linux i386 binaries (build 130)
# and Windows binaries (build 128), plus the Portfolio 2.5 headers and
# libraries. The devkit lives only in this image, never in the repo
# (CLAUDE.md: no SDK files in core/ or platform/). Only bin/, include/,
# lib/, takeme/ (the boot disc base files: Portfolio OS, boot code, signatures)
# and README.md are kept. The native Linux compiler is used; Wine is
# not installed (see docs/M0A_NORCROFT.md, "Which Norcroft build").
ARG DEVKIT_COMMIT=e997dc336ec7173126203c7107af02ed0577cc4f
RUN git clone --filter=blob:none --no-checkout \
      https://github.com/trapexit/3do-devkit.git /tmp/devkit \
 && git -C /tmp/devkit checkout -q ${DEVKIT_COMMIT} \
 && mkdir -p /opt/3do-devkit \
 && cp -a /tmp/devkit/bin /tmp/devkit/include /tmp/devkit/lib \
          /tmp/devkit/README.md /tmp/devkit/takeme /opt/3do-devkit/ \
 && echo ${DEVKIT_COMMIT} > /opt/3do-devkit/COMMIT \
 && rm -rf /tmp/devkit
ENV TDO_DEVKIT_PATH=/opt/3do-devkit

# Opera, the 3DO emulator as a libretro core, at a pinned commit, for the
# headless emulator tests (Tier 2, tools/emu/oprun). Built from source
# here; only the core, its licence, libretro.h and the commit id are kept.
# It boots discs with its built-in open boot ROM (trapexit's opera-boot),
# so no 3DO BIOS is needed; a BIOS file is never part of the image.
ARG OPERA_COMMIT=973f5dd1b9a85b9631c837c3de91bfac976487c7
RUN git clone --filter=blob:none --no-checkout \
      https://github.com/libretro/opera-libretro.git /tmp/opera \
 && git -C /tmp/opera checkout -q ${OPERA_COMMIT} \
 && make -C /tmp/opera -j4 platform=unix > /tmp/opera-build.log 2>&1 \
 && mkdir -p /opt/opera/include \
 && cp /tmp/opera/opera_libretro.so /tmp/opera/LICENSE /opt/opera/ \
 && cp /tmp/opera/libretro-common/include/libretro.h /opt/opera/include/ \
 && echo ${OPERA_COMMIT} > /opt/opera/COMMIT \
 && rm -rf /tmp/opera /tmp/opera-build.log
ENV OPERA_CORE=/opt/opera/opera_libretro.so
ENV PATH=/opt/3do-devkit/bin/buildtools/linux:/opt/3do-devkit/bin/tools/linux:/opt/3do-devkit/bin/compiler/linux:$PATH

WORKDIR /work
