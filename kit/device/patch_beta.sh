#!/bin/sh
# 让前端能读取设备端实际生效的 webhook 配置（sms_webhook.json）。
# 在 adol beta.sh 的 install_web() 里、挂载 shadow 之前加一行软链；
# 幂等：已打过补丁则直接退出。
B=/mnt/userdata/adol/beta.sh
[ -f "$B" ] || exit 0
if grep -q 'sms_webhook.json' "$B" 2>/dev/null; then
    echo "    beta.sh already patched"
    exit 0
fi
cp -p "$B" "$B.bak.ims" 2>/dev/null || true
N=$(grep -n 'ln -sf /etc_ro/mmi ' "$B" 2>/dev/null | head -n 1 | cut -d: -f1)
if [ -z "$N" ]; then
    N=$(grep -n 'mount --bind "\$SH" "\$WEB"' "$B" 2>/dev/null | head -n 1 | cut -d: -f1)
fi
if [ -z "$N" ]; then
    echo "    WARN: anchor not found in beta.sh, skip"
    exit 0
fi
sed -i "${N}a\\    ln -sf \"\$BASE/sms_webhook.json\" \"\$SH/sms_webhook.json\" 2>/dev/null || :" "$B"
if grep -q 'sms_webhook.json' "$B"; then
    echo "    beta.sh patched (line $N)"
else
    echo "    WARN: patch verify failed"
fi
exit 0
