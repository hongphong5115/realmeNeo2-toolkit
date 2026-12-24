#!/usr/bin/env bash
# Build RMX3370 4.19.157 kernel, patch kpimg v0xe00 (if enabled), and package Image-only AnyKernel3 zip.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
WIN_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
BASE_DIR="${BASE_DIR:-$HOME/realmeNeo2}"
KERNEL_DIR="${KERNEL_DIR:-$BASE_DIR/kernel}"
TOOLCHAIN_DIR="${TOOLCHAIN_DIR:-$BASE_DIR/toolchain/clang-10}"
ENABLE_KPM="${ENABLE_KPM:-1}"
OUT_ZIP="${OUT_ZIP:-$WIN_ROOT/out/realmeNeo2-rui4-sukisu-419-full-4.19.157.zip}"

export PATH="$TOOLCHAIN_DIR/bin:$PATH"
cd "$KERNEL_DIR"

echo "[1/4] Configuring vendor/kona-perf_defconfig & installing UAPI headers (for KSU_PREINIT)..."
make O=out ARCH=arm64 CC=clang LD=ld.lld \
  AR=llvm-ar NM=llvm-nm OBJCOPY=llvm-objcopy OBJDUMP=llvm-objdump STRIP=llvm-strip \
  CROSS_COMPILE=aarch64-linux-gnu- CROSS_COMPILE_ARM32=arm-linux-gnueabi- \
  vendor/kona-perf_defconfig < /dev/null
make O=out ARCH=arm64 CC=clang LD=ld.lld \
  AR=llvm-ar NM=llvm-nm OBJCOPY=llvm-objcopy OBJDUMP=llvm-objdump STRIP=llvm-strip \
  CROSS_COMPILE=aarch64-linux-gnu- CROSS_COMPILE_ARM32=arm-linux-gnueabi- \
  olddefconfig < /dev/null
make O=out ARCH=arm64 headers_install < /dev/null || true
test -f out/usr/include/linux/unistd.h

echo "[2/4] Building kernel Image..."
export KBUILD_BUILD_VERSION="${KBUILD_BUILD_VERSION:-1}"
export KBUILD_BUILD_TIMESTAMP="${KBUILD_BUILD_TIMESTAMP:-Mon Oct 14 18:50:16 CST 2024}"
export KBUILD_BUILD_USER="${KBUILD_BUILD_USER:-root}"
export KBUILD_BUILD_HOST="${KBUILD_BUILD_HOST:-dg02-pool06-kvm9}"
export KBUILD_BUILD_COMPILER="${KBUILD_BUILD_COMPILER:-clang version 10.0.7 for Android NDK, GNU ld (binutils-2.27-bd24d23f) 2.27.0.20170315}"
make -j"$(nproc)" O=out ARCH=arm64 CC=clang LD=ld.lld \
  AR=llvm-ar NM=llvm-nm OBJCOPY=llvm-objcopy OBJDUMP=llvm-objdump STRIP=llvm-strip \
  CROSS_COMPILE=aarch64-linux-gnu- CROSS_COMPILE_ARM32=arm-linux-gnueabi- \
  Image

IMAGE_PATH="$KERNEL_DIR/out/arch/arm64/boot/Image"
mkdir -p /tmp/kpm_build "$WIN_ROOT/out/raw"
cp "$IMAGE_PATH" /tmp/kpm_build/Image

if [ "$ENABLE_KPM" = "1" ]; then
  echo "[3/4] Patching Image with SukiSU kpimg v0xe00..."
  KPTOOLS="$WIN_ROOT/tools/kpm/kptools-linux"
  KPIMG="$WIN_ROOT/tools/kpm/kpimg"
  chmod +x "$KPTOOLS"
  "$KPTOOLS" -p -i /tmp/kpm_build/Image -k "$KPIMG" -o /tmp/kpm_build/oImage
  "$KPTOOLS" -l -i /tmp/kpm_build/oImage | grep -q "patched=true"
  "$KPTOOLS" -l -i /tmp/kpm_build/oImage | grep -q "version=0xe00"
  cp /tmp/kpm_build/oImage "$WIN_ROOT/out/raw/Image-sukisu-all-ext-kpm"
  PACK_IMAGE=/tmp/kpm_build/oImage
else
  echo "[3/4] Skipping kpimg patch (ENABLE_KPM=$ENABLE_KPM)..."
  cp /tmp/kpm_build/Image "$WIN_ROOT/out/raw/Image-raw"
  PACK_IMAGE=/tmp/kpm_build/Image
fi

echo "[4/4] Packaging Image-only AnyKernel3 zip -> $OUT_ZIP"
rm -rf /tmp/ak3_pkg
cp -r "$WIN_ROOT/tools/AnyKernel3" /tmp/ak3_pkg
cp "$WIN_ROOT/anykernel/anykernel.sh" /tmp/ak3_pkg/anykernel.sh
cp "$PACK_IMAGE" /tmp/ak3_pkg/Image
mkdir -p "$(dirname "$OUT_ZIP")"
(cd /tmp/ak3_pkg && zip -r9 "$OUT_ZIP" Image anykernel.sh META-INF tools modules patch ramdisk -x "*.git*" >/dev/null)
rm -rf /tmp/ak3_pkg /tmp/kpm_build

ls -lh "$OUT_ZIP"
