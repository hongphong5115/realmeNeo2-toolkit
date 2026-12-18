#!/system/bin/sh
MODDIR=${0%/*}

if [ -x "$MODDIR/bin/soterctl" ]; then
    "$MODDIR/bin/soterctl" clear
fi

rm -f /data/adb/ksu/bin/soterctl
rm -rf /data/adb/soter_remover
exit 0
