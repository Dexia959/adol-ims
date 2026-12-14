#!/bin/sh
# zxct-ims rollback (device side).
# Restores vendor web files, removes the IMS payload and boot entries.
# The web shadow is rebuilt by beta.sh on the next boot (no heavy remount here).
set -e
BASE=/mnt/userdata
KIT=/tmp/ims-kit

echo "[1/6] stop daemon"
if [ -f /tmp/zxct-ims.pid ]; then
    kill "$(cat /tmp/zxct-ims.pid 2>/dev/null)" 2>/dev/null || true
fi
rm -rf /tmp/zxct-ims-autostart
rm -f /tmp/zxct-ims /tmp/zxct-ims.next /tmp/zxct-ims.status /tmp/zxct-ims.pid /tmp/zxct-ims.log

echo "[2/6] remove program and config"
rm -f "$BASE/zxct-ims.gz" "$BASE/zxct-ims" "$BASE/smsnotify.arm"
rm -rf "$BASE/smsims"
rm -rf "$BASE/zxct-ims-start"

echo "[3/6] restore vendor web files"
for pair in \
    "$KIT/backup/app.js.orig:$BASE/adol/app.js" \
    "$KIT/backup/index.html.orig:$BASE/adol/index.html" \
    "$KIT/backup/web.md5.orig:$BASE/adol/web.md5"; do
    src=${pair%%:*}
    dst=${pair#*:}
    rm -f "$dst"
    cp -f "$src" "$dst"
    chmod 666 "$dst"
    echo "    restore $dst"
done

echo "[4/6] restore nv"
cur=$(nv get path_sh 2>/dev/null)
if [ "$cur" = "$BASE/zxct-ims-start" ]; then
    nv set path_sh=/sbin >/dev/null
    echo "    path_sh -> /sbin"
else
    if [ -n "$cur" ] && [ -f "$cur/global.sh" ] && [ ! -L "$cur/global.sh" ] && grep -q 'zxct-ims startup begin' "$cur/global.sh" 2>/dev/null; then
        script="$cur/global.sh"
        cp -p "$script" "$script.next"
        sed '/^# zxct-ims startup begin$/,/^# zxct-ims startup end$/d' "$script" > "$script.clean"
        mv "$script.clean" "$script.next"
        mv "$script.next" "$script"
        echo "    hook removed from $script"
    fi
fi
nv save >/dev/null 2>&1 || true

echo "[5/6] verify web files"
for n in index.html app.js app.css favicon.ico; do
    want=$(grep " $n\$" "$BASE/adol/web.md5" 2>/dev/null | cut -d' ' -f1)
    got=$(md5sum "$BASE/adol/$n" 2>/dev/null | cut -d' ' -f1)
    if [ -n "$want" ] && [ "$want" = "$got" ]; then echo "    md5 OK   $n"; else echo "    md5 FAIL $n"; fi
done

echo "[6/6] rollback finished (sms.db kept); reboot to restore vendor web"
sync
exit 0
