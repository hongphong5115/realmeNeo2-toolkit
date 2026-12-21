#!/system/bin/sh
CONFIG_DIR="/data/adb/susfs_manager"
AP_BIN="/data/adb/ap/bin"

ui_print "- Installing SuSFS v2.4.0 (susfs4ksu)"

mkdir -p "$CONFIG_DIR" "$CONFIG_DIR/backups"
chmod 700 "$CONFIG_DIR" "$CONFIG_DIR/backups"

set_perm_recursive "$MODPATH" 0 0 0755 0644
set_perm "$MODPATH/bin/ksu_susfs" 0 0 0755
set_perm "$MODPATH/bin/susfs_ctl" 0 0 0755
set_perm "$MODPATH/post-fs-data.sh" 0 0 0755
set_perm "$MODPATH/post-mount.sh" 0 0 0755
set_perm "$MODPATH/service.sh" 0 0 0755
set_perm "$MODPATH/boot-completed.sh" 0 0 0755
set_perm "$MODPATH/action.sh" 0 0 0755
set_perm "$MODPATH/uninstall.sh" 0 0 0755

if [ -d "$AP_BIN" ]; then
    ln -sf "/data/adb/modules/susfs4ksu/bin/ksu_susfs" "$AP_BIN/ksu_susfs"
    ln -sf "/data/adb/modules/susfs4ksu/bin/susfs_ctl" "$AP_BIN/susfs_ctl"
fi

# Clean legacy module directory if migrating from susfs_manager_apatch
rm -rf /data/adb/modules/susfs_manager_apatch /data/adb/modules_update/susfs_manager_apatch 2>/dev/null || true

"$MODPATH/bin/susfs_ctl" init-config >/dev/null 2>&1 || true
