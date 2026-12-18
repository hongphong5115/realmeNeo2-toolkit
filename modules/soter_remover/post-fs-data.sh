#!/system/bin/sh
MODDIR=${0%/*}
"$MODDIR/bin/soterctl" apply boot
exit 0
