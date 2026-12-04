#!/bin/bash
# SPDX-FileCopyrightText: Copyright 2026 Amberlith contributors
# SPDX-License-Identifier: GPL-3.0-or-later
#
# mkpsxiso from source (docs/PS1.md, "Its disc"): the tool PSn00bSDK makes PS1 discs with, which writes a CUE and a
# BIN of raw 2352-byte sectors, each with its EDC and ECC, from an XML project. Its release v2.30, held to the
# commit its tag names, with its submodules at the commits that commit pins; built without libFLAC, which only its
# audio tracks need. GPL-2.0; it runs where the disc is made, and nothing of it is on the disc.
#
#   tools/mkpsxiso.sh PREFIX        PREFIX/bin/mkpsxiso, its source and build under PREFIX.work
#
# It needs git, CMake 3.25 or newer and a C and C++ compiler.
set -euo pipefail

TAG=v2.30
COMMIT=54fb1644ed8741223583e2dcda358b75a205e214
REPO=https://github.com/Lameguy64/mkpsxiso

[ $# -eq 1 ] || { echo "usage: tools/mkpsxiso.sh PREFIX" >&2; exit 2; }
PREFIX=$(realpath -m "$1")
WORK=$PREFIX.work
JOBS=${JOBS:-$(nproc)}
say() { echo "mkpsxiso.sh: $*"; }
mkdir -p "$PREFIX/bin" "$WORK"
if [ ! -d "$WORK/src/.git" ]; then
    GIT_TERMINAL_PROMPT=0 git clone -q --branch "$TAG" --recurse-submodules --shallow-submodules "$REPO" "$WORK/src"
fi
got=$(git -C "$WORK/src" rev-parse HEAD)
if [ "$got" != "$COMMIT" ]; then
    echo "mkpsxiso.sh: $TAG is at $got, not $COMMIT: its tag moved" >&2
    exit 1
fi
say "$TAG at $COMMIT"
cmake -S "$WORK/src" -B "$WORK/build" -DCMAKE_BUILD_TYPE=Release -DMKPSXISO_NO_LIBFLAC=1 > "$WORK/configure.log" 2>&1 || {
    echo "mkpsxiso.sh: the configure failed; the end of $WORK/configure.log:" >&2
    tail -n 60 "$WORK/configure.log" >&2
    exit 1
}
cmake --build "$WORK/build" --target mkpsxiso -j "$JOBS" > "$WORK/build.log" 2>&1 || {
    echo "mkpsxiso.sh: the build failed; the end of $WORK/build.log:" >&2
    tail -n 60 "$WORK/build.log" >&2
    exit 1
}
made=$(find "$WORK/build" -type f -name mkpsxiso -perm -u+x | head -n 1)
if [ -z "$made" ]; then
    echo "mkpsxiso.sh: the build made no mkpsxiso under $WORK/build" >&2
    exit 1
fi
install -m 755 "$made" "$PREFIX/bin/mkpsxiso"
say "$PREFIX/bin/mkpsxiso"
