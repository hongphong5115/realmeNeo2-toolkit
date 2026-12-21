#!/usr/bin/env bash
# Build standalone selinux_hide.kpm for RMX3370RU (4.19.157-perf+ APatch kpimg v0xe00).
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
WIN_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
BASE_DIR="${BASE_DIR:-$HOME/realmeNeo2}"
TOOLCHAIN_DIR="${TOOLCHAIN_DIR:-$BASE_DIR/toolchain/clang-10}"
KP_DIR="${KP_DIR:-$BASE_DIR/ext/KernelPatch}"
OUT_DIR="${OUT_DIR:-$WIN_ROOT/out/kpm}"

BUILD_TMP="/tmp/kpm_selinux_hide_build"
rm -rf "$BUILD_TMP"
mkdir -p "$BUILD_TMP" "$OUT_DIR"
cp "$WIN_ROOT/kpm/selinux_hide/"*.c "$WIN_ROOT/kpm/selinux_hide/"*.h "$WIN_ROOT/kpm/selinux_hide/Makefile" "$BUILD_TMP/"
sed -i 's/\r$//' "$BUILD_TMP/"*

make -C "$BUILD_TMP" KP_DIR="$KP_DIR" TOOLCHAIN_DIR="$TOOLCHAIN_DIR" clean all
cp "$BUILD_TMP/selinux_hide.kpm" "$OUT_DIR/selinux_hide.kpm"
rm -rf "$BUILD_TMP"

"$TOOLCHAIN_DIR/bin/llvm-readelf" -h "$OUT_DIR/selinux_hide.kpm" | grep -E "Class:|Type:|Machine:"
echo "=== Undefined symbols (must be KP core exports only) ==="
"$TOOLCHAIN_DIR/bin/llvm-nm" -u "$OUT_DIR/selinux_hide.kpm"
(cd "$OUT_DIR" && sha256sum selinux_hide.kpm > selinux_hide.kpm.sha256)
cat "$OUT_DIR/selinux_hide.kpm.sha256"
ls -lh "$OUT_DIR/selinux_hide.kpm"
