#!/bin/sh
# zxct-ims install (device side).
# Flash-friendly: compares md5 first (re-runs write nothing), removes the old
# file before writing so jffs2 can reclaim space, checks free space up front,
# and leaves the web shadow rebuild to the reboot (beta.sh boot).
set -e
BASE=/mnt/userdata
KIT=/tmp/ims-kit

md5of() { md5sum "$1" 2>/dev/null | cut -d' ' -f1; }

# 0 = same content already installed
same_file() {
    [ -f "$2" ] && [ "$(md5of "$1")" = "$(md5of "$2")" ]
}

install_file() {
    src=$1; dst=$2; mode=$3
    if [ ! -f "$src" ]; then
        echo "    keep  $dst (unchanged, not re-uploaded)"
        return 0
    fi
    if same_file "$src" "$dst"; then
        chmod "$mode" "$dst" 2>/dev/null || true
        echo "    keep  $dst"
        return 0
    fi
    rm -f "$dst"
    cp -f "$src" "$dst"
    chmod "$mode" "$dst" 2>/dev/null || true
    echo "    write $dst"
}

echo "[1/6] stop old daemon"
if [ -f /tmp/zxct-ims.pid ]; then
    kill "$(cat /tmp/zxct-ims.pid 2>/dev/null)" 2>/dev/null || true
fi
rm -rf /tmp/zxct-ims-autostart
rm -f /tmp/zxct-ims.status /tmp/zxct-ims.pid /tmp/zxct-ims.log

echo "[2/6] check free space"
mkdir -p "$BASE/smsims" "$BASE/zxct-ims-start" "$BASE/adol"
NEED=0
for pair in \
    "$KIT/payload/zxct-ims.gz:$BASE/zxct-ims.gz" \
    "$KIT/payload/smsnotify.arm:$BASE/smsnotify.arm" \
    "$KIT/payload/start.sh:$BASE/zxct-ims-start/start.sh" \
    "$KIT/payload/global.sh:$BASE/zxct-ims-start/global.sh" \
    "$KIT/payload/app.js:$BASE/adol/app.js" \
    "$KIT/payload/index.html:$BASE/adol/index.html" \
    "$KIT/payload/web.md5:$BASE/adol/web.md5"; do
    src=${pair%%:*}
    dst=${pair#*:}
    [ -f "$src" ] || continue
    if ! same_file "$src" "$dst"; then
        size=$(wc -c < "$src")
        NEED=$(expr "$NEED" + "$size")
    fi
done
FREE=$(df -k "$BASE" 2>/dev/null | awk 'NR==2 {print $4}')
FREE=${FREE:-0}
NEED_KB=$(expr "$NEED" / 1024 + 256)
echo "    need ${NEED_KB}KB, free ${FREE}KB"
if [ "$NEED" -gt 0 ] && [ "$FREE" -lt "$NEED_KB" ]; then
    echo "ERROR: userdata free space too low (need ${NEED_KB}KB, have ${FREE}KB)."
    echo "       delete old SMS or unused files, then run this script again."
    exit 3
fi

sh /tmp/ims-kit/device/patch_beta.sh
echo "[3/6] install files"
install_file "$KIT/payload/zxct-ims.gz" "$BASE/zxct-ims.gz" 666
install_file "$KIT/payload/smsnotify.arm" "$BASE/smsnotify.arm" 700
install_file "$KIT/payload/start.sh" "$BASE/zxct-ims-start/start.sh" 700
install_file "$KIT/payload/global.sh" "$BASE/zxct-ims-start/global.sh" 700
install_file "$KIT/payload/app.js" "$BASE/adol/app.js" 666
install_file "$KIT/payload/index.html" "$BASE/adol/index.html" 666
install_file "$KIT/payload/web.md5" "$BASE/adol/web.md5" 666
if [ ! -f "$BASE/smsims/smsims.conf" ]; then
    cp -f "$KIT/payload/smsims.conf" "$BASE/smsims/smsims.conf"
    chmod 600 "$BASE/smsims/smsims.conf"
    echo "    write $BASE/smsims/smsims.conf"
fi
chmod 600 "$BASE/smsims/smsims.conf" 2>/dev/null || true

echo "[4/6] write nv"
nv set need_support_sms=yes >/dev/null 2>&1 || true
nv set sms_nv_capability=100 >/dev/null 2>&1 || true
cur=$(nv get path_sh 2>/dev/null)
if [ "$cur" = "/sbin" ] || [ -z "$cur" ] || [ "$cur" = "$BASE/zxct-ims-start" ]; then
    nv set "path_sh=$BASE/zxct-ims-start" >/dev/null
else
    script="$cur/global.sh"
    if [ -f "$script" ] && [ ! -L "$script" ] && [ -w "$script" ]; then
        cp -p "$script" "$script.next"
        sed '/^# zxct-ims startup begin$/,/^# zxct-ims startup end$/d' "$script" > "$script.clean"
        { head -n 1 "$script.clean"; cat "$KIT/payload/hook.sh"; sed '1d' "$script.clean"; } > "$script.next"
        rm -f "$script.clean"
        mv "$script.next" "$script"
        echo "    hook added to $script"
    else
        echo "    WARN: path_sh=$cur, fallback to standalone global.sh"
        nv set "path_sh=$BASE/zxct-ims-start" >/dev/null
    fi
fi
nv save >/dev/null 2>&1 || true

echo "[5/6] ensure adol autostart"
if ! grep -q 'adol/beta.sh' /etc/rc 2>/dev/null; then
    if mount -o remount,rw / >/dev/null 2>&1; then
        echo '(sleep 8; [ -f /mnt/userdata/adol/beta.sh ] && sh /mnt/userdata/adol/beta.sh boot >/dev/null 2>&1) &' >> /etc/rc
        sync
        mount -o remount,ro / >/dev/null 2>&1 || true
        echo "    adol boot line added"
    else
        echo "    WARN: /etc/rc not writable"
    fi
fi

echo "[6/6] verify files"
for n in index.html app.js app.css favicon.ico; do
    want=$(grep " $n\$" "$BASE/adol/web.md5" 2>/dev/null | cut -d' ' -f1)
    got=$(md5of "$BASE/adol/$n")
    if [ -n "$want" ] && [ "$want" = "$got" ]; then echo "    md5 OK   $n"; else echo "    md5 FAIL $n"; fi
done
echo "install finished; reboot to rebuild the web shadow and start IMS"
sync
exit 0
