#!/bin/bash
# build_a52q.sh <kernel source> <output dir>
# Put Proton clang 13 (bin/) in PATH first.
set -e
A=$(realpath "$1"); mkdir -p "$2"; O=$(realpath "$2")
export ARCH=arm64 SUBARCH=arm64 KBUILD_BUILD_USER=dpi KBUILD_BUILD_HOST=SWDG5917
export LOCALVERSION="" KBUILD_BUILD_VERSION=8
export KBUILD_BUILD_TIMESTAMP="Wed Sep 17 11:43:52 KST 2025"
M=(make -C "$A" O="$O" CC=clang REAL_CC=clang HOSTCC=gcc LD=ld.lld AR=llvm-ar NM=llvm-nm
   CROSS_COMPILE=aarch64-linux-gnu- CROSS_COMPILE_ARM32=arm-linux-gnueabi-
   CLANG_TRIPLE=aarch64-linux-gnu- CONFIG_BUILD_ARM64_DT_OVERLAY=y DTC_EXT="$A/tools/dtc")
"${M[@]}" a52q_a17_defconfig
"${M[@]}" -j"$(nproc)"
