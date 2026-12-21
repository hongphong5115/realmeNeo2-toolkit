#!/usr/bin/env bash
# Build static zero-dependency AArch64 ksu_susfs CLI using ZyC Clang 10 + ld.lld.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
WIN_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
BASE_DIR="${BASE_DIR:-$HOME/realmeNeo2}"
TOOLCHAIN_DIR="${TOOLCHAIN_DIR:-$BASE_DIR/toolchain/clang-10}"
OUT_DIR="${OUT_DIR:-$WIN_ROOT/out/bin}"

mkdir -p "$OUT_DIR"
TMP_DIR="/tmp/ksu_susfs_build"
rm -rf "$TMP_DIR"
mkdir -p "$TMP_DIR/kpm/susfs_v240" "$TMP_DIR/kpm/selinux_hide" "$TMP_DIR/userspace/ksu_susfs"
cp "$WIN_ROOT/kpm/susfs_v240/susfs_uapi.h" "$TMP_DIR/kpm/susfs_v240/"
cp "$WIN_ROOT/kpm/selinux_hide/selinux_hide_uapi.h" "$TMP_DIR/kpm/selinux_hide/"
cp "$WIN_ROOT/userspace/ksu_susfs/ksu_susfs.c" "$TMP_DIR/userspace/ksu_susfs/"
sed -i 's/\r$//' "$TMP_DIR/kpm/susfs_v240/susfs_uapi.h" "$TMP_DIR/kpm/selinux_hide/selinux_hide_uapi.h" "$TMP_DIR/userspace/ksu_susfs/ksu_susfs.c"

"$TOOLCHAIN_DIR/bin/clang" \
    --target=aarch64-linux-gnu -O2 -Wall -Wextra -Wno-unused-parameter \
    -DKSU_SUSFS_NOSTDLIB -ffreestanding \
    -nostdlib -static -fno-stack-protector -fno-builtin -fuse-ld=lld \
    -o "$OUT_DIR/ksu_susfs" "$TMP_DIR/userspace/ksu_susfs/ksu_susfs.c"

rm -rf "$TMP_DIR"
"$TOOLCHAIN_DIR/bin/llvm-readelf" -h "$OUT_DIR/ksu_susfs" | grep -E "Class:|Type:|Machine:"
(cd "$OUT_DIR" && sha256sum ksu_susfs > ksu_susfs.sha256)
cat "$OUT_DIR/ksu_susfs.sha256"
ls -lh "$OUT_DIR/ksu_susfs"
