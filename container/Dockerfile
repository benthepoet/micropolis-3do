# SPDX-License-Identifier: GPL-3.0-or-later
# Pinned build environment for the Micropolis 3DO port.
# Every build (reference, port, ISO) runs inside this image.
# Base image is pinned by digest; packages come from a fixed
# snapshot.debian.org timestamp so rebuilding the image gives the
# same tool versions.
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
      universal-ctags valgrind libc6-dbg:i386 \
 && ln -s /usr/bin/gcc-12 /usr/local/bin/gcc \
 && ln -s /usr/bin/clang-14 /usr/local/bin/clang \
 && rm -rf /var/lib/apt/lists/*

# NOT FINAL: Wine and the Norcroft toolchain (3do-devkit), which
# PORT_PLAN requires in this same image, are added by the M0a
# Norcroft/ISO branch. The image tag changes then.

WORKDIR /work
