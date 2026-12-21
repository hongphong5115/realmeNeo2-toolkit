#!/system/bin/sh
# customize.sh - APatch module installer for SuSFS Manager v2.4.0

CONFIG_DIR="/data/adb/susfs_manager"
AP_BIN="/data/adb/ap/bin"

ui_print "- Installing SuSFS Manager (APatch) v2.4.0"

mkdir -p "$CONFIG_DIR" "$CONFIG_DIR/backups"
chmod 700 "$CONFIG_DIR" "$CONFIG_DIR/backups"

set_perm_recursive "$MODPATH" 0 0 0755 0644
set_perm "$MODPATH/bin/ksu_susfs" 0 0 0755
set_perm "$MODPATH/bin/susfs_ctl" 0 0 0755
set_perm "$MODPATH/post-fs-data.sh" 0 0 0755
set_perm "$MODPATH/post-mount.sh" 0 0 0755
set_perm "$MODPATH/service.sh" 0 0 0755
set_perm "$MODPATH/boot-completed.sh" 0 0 0755
set_perm "$MODPATH/uninstall.sh" 0 0 0755

if [ -d "$AP_BIN" ]; then
    ln -sf "/data/adb/modules/susfs_manager_apatch/bin/ksu_susfs" "$AP_BIN/ksu_susfs"
    ln -sf "/data/adb/modules/susfs_manager_apatch/bin/susfs_ctl" "$AP_BIN/susfs_ctl"
    ui_print "- Linked ksu_susfs & susfs_ctl into $AP_BIN"
fi

# Initialize default config only if none exists
"$MODPATH/bin/susfs_ctl" init-config >/dev/null 2>&1 || true

ui_print "- Note: Ensure susfs_v240.kpm is loaded in APatch KPModule."
ui_print "- Open APatch Manager -> Modules -> SuSFS Manager -> WebUI to configure."
