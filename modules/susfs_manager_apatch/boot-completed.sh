#!/system/bin/sh
MODDIR="${0%/*}"
[ -x "$MODDIR/bin/susfs_ctl" ] && "$MODDIR/bin/susfs_ctl" apply-stage boot-completed
