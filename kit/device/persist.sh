#!/bin/sh
# zxct-ims persist (device side).
# Restores missing/changed payload files and the boot chain without rewriting
# unchanged files, then leaves the web shadow rebuild to the next boot.
set -e
BASE=/mnt/userdata
KIT=/tmp/ims-kit

md5of() { md5sum "$1" 2>/dev/null | cut -d' ' -f1; }
same_file() { [ -f "$2" ] && [ "$(md5of "$1")" = "$(md5of "$2")" ]; }

install_file() {
    src=$1; dst=$2; mode=$3
    if [ ! -f "$src" ]; then
        return 0
    fi
    if same_file "$src" "$dst"; then
        chmod "$mode" "$dst" 2>/dev/null || true
        return 0
    fi
    mkdir -p "$(dirname "$dst")"
    rm -f "$dst"
    cp -f "$src" "$dst"
    chmod "$mode" "$dst" 2>/dev/null || true
    echo "    write $dst"
}

sh /tmp/ims-kit/device/patch_beta.sh
echo "[1/4] restore payload"
install_file "$KIT/payload/zxct-ims.gz" "$BASE/zxct-ims.gz" 666
install_file "$KIT/payload/smsnotify.arm" "$BASE/smsnotify.arm" 700
install_file "$KIT/payload/start.sh" "$BASE/zxct-ims-start/start.sh" 700
install_file "$KIT/payload/global.sh" "$BASE/zxct-ims-start/global.sh" 700
install_file "$KIT/payload/app.js" "$BASE/adol/app.js" 666
install_file "$KIT/payload/index.html" "$BASE/adol/index.html" 666
install_file "$KIT/payload/web.md5" "$BASE/adol/web.md5" 666
if [ ! -f "$BASE/smsims/smsims.conf" ]; then
    mkdir -p "$BASE/smsims"
    cp -f "$KIT/payload/smsims.conf" "$BASE/smsims/smsims.conf"
    chmod 600 "$BASE/smsims/smsims.conf"
    echo "    write $BASE/smsims/smsims.conf"
fi

echo "[2/4] write nv"
nv set need_support_sms=yes >/dev/null 2>&1 || true
nv set sms_nv_capability=100 >/dev/null 2>&1 || true
cur=$(nv get path_sh 2>/dev/null)
if [ "$cur" = "/sbin" ] || [ -z "$cur" ] || [ "$cur" = "$BASE/zxct-ims-start" ]; then
    nv set "path_sh=$BASE/zxct-ims-start" >/dev/null
else
    script="$cur/global.sh"
    if [ -f "$script" ] && [ ! -L "$script" ] && [ -w "$script" ] && ! grep -q 'zxct-ims startup begin' "$script"; then
        cp -p "$script" "$script.next"
        sed '/^# zxct-ims startup begin$/,/^# zxct-ims startup end$/d' "$script" > "$script.clean"
        { head -n 1 "$script.clean"; cat "$KIT/payload/hook.sh"; sed '1d' "$script.clean"; } > "$script.next"
        rm -f "$script.clean"
        mv "$script.next" "$script"
        echo "    hook added to $script"
    fi
fi
nv save >/dev/null 2>&1 || true

echo "[3/4] ensure adol autostart"
if ! grep -q 'adol/beta.sh' /etc/rc 2>/dev/null; then
    if mount -o remount,rw / >/dev/null 2>&1; then
        echo '(sleep 8; [ -f /mnt/userdata/adol/beta.sh ] && sh /mnt/userdata/adol/beta.sh boot >/dev/null 2>&1) &' >> /etc/rc
        sync
        mount -o remount,ro / >/dev/null 2>&1 || true
        echo "    adol boot line added"
    fi
fi

echo "[4/4] verify web files"
for n in index.html app.js app.css favicon.ico; do
    want=$(grep " $n\$" "$BASE/adol/web.md5" 2>/dev/null | cut -d' ' -f1)
    got=$(md5of "$BASE/adol/$n")
    if [ -n "$want" ] && [ "$want" = "$got" ]; then echo "    md5 OK   $n"; else echo "    md5 FAIL $n"; fi
done
echo "persist finished; reboot to rebuild the web shadow"
sync
exit 0
