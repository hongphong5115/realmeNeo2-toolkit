#!/system/bin/sh
if pm path org.susfs.manager >/dev/null 2>&1; then
    am start -n org.susfs.manager/.MainActivity >/dev/null 2>&1
else
    echo "SuSFS app (org.susfs.manager) is not installed."
    exit 1
fi
