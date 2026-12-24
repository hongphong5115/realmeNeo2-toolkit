#!/system/bin/sh
SKIPUNZIP=0

ui_print "- Installing RMX3370 Systemless Soter Remover (NoMount)..."

chmod 0755 "$MODPATH/bin/soterctl"
chmod 0755 "$MODPATH/post-fs-data.sh"
chmod 0755 "$MODPATH/service.sh"
chmod 0755 "$MODPATH/uninstall.sh"

NM_BIN="/data/adb/modules/nomount/bin/nm"
[ -x "$NM_BIN" ] || NM_BIN="/data/adb/ksu/bin/nm"

if [ ! -x "$NM_BIN" ] || ! NM_VER=$("$NM_BIN" version 2>/dev/null); then
    abort "! NoMount CLI/driver not found. Install NoMount v2.4.0+ first."
fi
ui_print "- Detected NoMount driver v${NM_VER}"

if "$MODPATH/bin/soterctl" init-vintf; then
    ui_print "- Generated clean VINTF XMLs in /data/adb/soter_remover/vintf"
else
    abort "! Failed to strip Soter entries from VINTF XMLs"
fi

if [ -d /data/adb/ksu/bin ]; then
    ln -sf /data/adb/modules/soter_remover/bin/soterctl /data/adb/ksu/bin/soterctl
    ui_print "- Linked CLI: /data/adb/ksu/bin/soterctl"
fi

"$MODPATH/bin/soterctl" apply live
ui_print "- Applied NoMount rules and stopped soter-1-0 (zero resetprop)"
ui_print "- Reminder: add the 11 client stub + firmware paths in SuSFS SUS Paths, then reboot."
