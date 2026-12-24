#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MOD_SRC="$ROOT_DIR/modules/soter_remover"
OUT_DIR="$ROOT_DIR/out/modules"

if [ ! -f "$MOD_SRC/module.prop" ]; then
    echo "ERROR: Missing $MOD_SRC/module.prop" >&2
    exit 1
fi

MOD_ID=$(grep '^id=' "$MOD_SRC/module.prop" | head -n1 | cut -d= -f2- | tr -d '\r')
MOD_VER=$(grep '^version=' "$MOD_SRC/module.prop" | head -n1 | cut -d= -f2- | tr -d '\r')
OUT_ZIP="$OUT_DIR/${MOD_ID}-${MOD_VER}.zip"

if ! command -v zip >/dev/null 2>&1; then
    echo "ERROR: 'zip' command not found. Install zip (e.g. sudo apt install zip)." >&2
    exit 1
fi

STAGE_DIR="$(mktemp -d /tmp/soter_remover_pkg.XXXXXX)"
trap 'rm -rf "$STAGE_DIR"' EXIT

cp -a "$MOD_SRC/." "$STAGE_DIR/"

# Enforce Unix LF line endings on all text files before packaging
find "$STAGE_DIR" -type f -exec sed -i 's/\r$//' {} +

chmod 0644 "$STAGE_DIR/module.prop" "$STAGE_DIR/skip_mount"
chmod 0755 "$STAGE_DIR/customize.sh" \
           "$STAGE_DIR/post-fs-data.sh" \
           "$STAGE_DIR/service.sh" \
           "$STAGE_DIR/uninstall.sh" \
           "$STAGE_DIR/bin/soterctl"

mkdir -p "$OUT_DIR"
rm -f "$OUT_ZIP"

(
    cd "$STAGE_DIR"
    zip -r9 "$OUT_ZIP" . -x '*.DS_Store'
)

echo "=== Zip contents ==="
unzip -l "$OUT_ZIP"

(
    cd "$OUT_DIR"
    sha256sum "${MOD_ID}-${MOD_VER}.zip" > SHA256SUMS.txt
)

echo "=== Built ==="
echo "Output : $OUT_ZIP"
cat "$OUT_DIR/SHA256SUMS.txt"
