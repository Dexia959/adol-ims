#!/bin/sh
# Status report. Used by 00/01/02/03 via run.sh.
echo "=========== firmware ==========="
nv get wa_inner_version 2>/dev/null
echo "=========== nv ==========="
echo "path_sh=$(nv get path_sh 2>/dev/null)"
echo "need_support_sms=$(nv get need_support_sms 2>/dev/null)"
echo "sms_nv_capability=$(nv get sms_nv_capability 2>/dev/null)"
echo "alk_sim_current=$(nv get alk_sim_current 2>/dev/null)"
echo "=========== program files ==========="
ls -l /mnt/userdata/zxct-ims.gz /mnt/userdata/smsnotify.arm /mnt/userdata/zxct-ims-start/start.sh 2>&1
echo "=========== web md5 ==========="
if [ -d /mnt/userdata/adol ]; then
    for n in index.html app.js app.css favicon.ico; do
        want=$(grep " $n\$" /mnt/userdata/adol/web.md5 2>/dev/null | cut -d' ' -f1)
        got=$(md5sum "/mnt/userdata/adol/$n" 2>/dev/null | cut -d' ' -f1)
        if [ -n "$want" ] && [ "$want" = "$got" ]; then echo "  OK   $n"; else echo "  FAIL $n"; fi
    done
    echo "  mounted /etc_ro/web:"
    md5sum /etc_ro/web/app.js /etc_ro/web/index.html 2>/dev/null | sed 's/^/    /'
fi
echo "=========== IMS runtime ==========="
echo "status: $(cat /tmp/zxct-ims.status 2>/dev/null)"
ps | grep zxct-ims | grep -v grep
netstat -lnt 2>/dev/null | grep 18765
echo "--- log tail ---"
if [ -f /tmp/zxct-ims.log ]; then
    LINES=$(wc -l < /tmp/zxct-ims.log)
    START=$(expr "$LINES" - 12 2>/dev/null || echo 1)
    [ "$START" -lt 1 ] && START=1
    sed -n "${START},${LINES}p" /tmp/zxct-ims.log
fi
echo "=========== network ==========="
ip route 2>/dev/null
echo "=========== storage / memory ==========="
df -k /mnt/userdata /mnt/imagefs / 2>/dev/null
head -4 /proc/meminfo
echo "=========== sms db ==========="
ls -l /mnt/userdata/etc_rw/sms.db 2>/dev/null
echo "=========== adol autostart ==========="
grep -c 'adol/beta.sh' /etc/rc 2>/dev/null
exit 0
