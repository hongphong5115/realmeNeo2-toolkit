#!/system/bin/sh
MODDIR=${0%/*}

i=0
while [ "$(getprop sys.boot_completed 2>/dev/null)" != "1" ] && [ "$i" -lt 120 ]; do
    sleep 1
    i=$((i + 1))
done

if [ -d /data/adb/ksu/bin ] && [ ! -L /data/adb/ksu/bin/soterctl ]; then
    ln -sf "$MODDIR/bin/soterctl" /data/adb/ksu/bin/soterctl
fi

"$MODDIR/bin/soterctl" apply live
exit 0
