#!/usr/bin/env bash
# Build clean-room Simonpunk SuSFS v2.4.0 KPM for RMX3370RU (4.19.157-perf+ APatch kpimg v0xe00).
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
WIN_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
BASE_DIR="${BASE_DIR:-$HOME/realmeNeo2}"
TOOLCHAIN_DIR="${TOOLCHAIN_DIR:-$BASE_DIR/toolchain/clang-10}"
KP_DIR="${KP_DIR:-$BASE_DIR/ext/KernelPatch}"
KP_TAG="${KP_TAG:-0.14.0}"
OUT_DIR="${OUT_DIR:-$WIN_ROOT/out/kpm}"

if [ ! -d "$KP_DIR/kernel/include" ]; then
  echo "[1/3] Cloning KernelPatch $KP_TAG SDK headers into $KP_DIR..."
  mkdir -p "$(dirname "$KP_DIR")"
  git clone --depth=1 -b "$KP_TAG" https://github.com/bmax121/KernelPatch.git "$KP_DIR"
else
  echo "[1/3] Using existing KernelPatch SDK at $KP_DIR"
fi

echo "[2/3] Building susfs_v240.kpm with ZyC Clang 10 + ld.lld..."
BUILD_TMP="/tmp/kpm_susfs_v240_build"
rm -rf "$BUILD_TMP"
mkdir -p "$BUILD_TMP" "$OUT_DIR"
cp "$WIN_ROOT/kpm/susfs_v240/"*.c "$WIN_ROOT/kpm/susfs_v240/"*.h "$WIN_ROOT/kpm/susfs_v240/Makefile" "$BUILD_TMP/"
sed -i 's/\r$//' "$BUILD_TMP/"*

make -C "$BUILD_TMP" KP_DIR="$KP_DIR" TOOLCHAIN_DIR="$TOOLCHAIN_DIR" clean all
cp "$BUILD_TMP/susfs_v240.kpm" "$OUT_DIR/susfs_v240.kpm"
rm -rf "$BUILD_TMP"

echo "[3/3] Verifying ELF64 AArch64 KPM binary, undefined symbols, and SHA-256..."
"$TOOLCHAIN_DIR/bin/llvm-readelf" -h "$OUT_DIR/susfs_v240.kpm" | grep -E "Class:|Type:|Machine:"
"$TOOLCHAIN_DIR/bin/llvm-readelf" -S "$OUT_DIR/susfs_v240.kpm" | grep -E "\.kpm\.info|\.kpm\.init|\.kpm\.ctl0|\.kpm\.exit|\.text"
echo "=== Undefined symbols (must be KP core exports only) ==="
"$TOOLCHAIN_DIR/bin/llvm-nm" -u "$OUT_DIR/susfs_v240.kpm"
(cd "$OUT_DIR" && sha256sum susfs_v240.kpm > susfs_v240.sha256)
cat "$OUT_DIR/susfs_v240.sha256"
ls -lh "$OUT_DIR/susfs_v240.kpm"
