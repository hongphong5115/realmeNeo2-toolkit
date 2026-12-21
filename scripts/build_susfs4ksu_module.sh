#!/usr/bin/env bash
# Package modules/susfs4ksu + out/bin/ksu_susfs into APatch flashable ZIP (no webroot)
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
WIN_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
MOD_SRC="$WIN_ROOT/modules/susfs4ksu"
CLI_BIN="$WIN_ROOT/out/bin/ksu_susfs"
OUT_DIR="$WIN_ROOT/out/modules"
ZIP_NAME="susfs4ksu-v2.4.0.zip"

if [ ! -f "$CLI_BIN" ]; then
    echo "ERROR: $CLI_BIN not found. Run scripts/build_ksu_susfs.sh first." >&2
    exit 1
fi

mkdir -p "$OUT_DIR"
STAGE="/tmp/susfs4ksu_stage"
rm -rf "$STAGE"
cp -a "$MOD_SRC" "$STAGE"
cp "$CLI_BIN" "$STAGE/bin/ksu_susfs"

for f in "$STAGE/module.prop" "$STAGE/"*.sh "$STAGE/bin/susfs_ctl"; do
    sed -i 's/\r$//' "$f"
done
chmod 755 "$STAGE/"*.sh "$STAGE/bin/ksu_susfs" "$STAGE/bin/susfs_ctl"

rm -f "$OUT_DIR/$ZIP_NAME"
(cd "$STAGE" && python3 -c "
import os, zipfile
out = '$OUT_DIR/$ZIP_NAME'
with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as zf:
    for root, _, files in os.walk('.'):
        for fn in sorted(files):
            full = os.path.join(root, fn)
            rel = os.path.relpath(full, '.')
            zf.write(full, rel)
")

rm -rf "$STAGE"
(cd "$OUT_DIR" && sha256sum "$ZIP_NAME" > "${ZIP_NAME}.sha256")
cat "$OUT_DIR/${ZIP_NAME}.sha256"
ls -lh "$OUT_DIR/$ZIP_NAME"
