#!/bin/sh
# 输出关键 nv（给电脑端备份/自检用）
for k in path_sh need_support_sms sms_nv_capability alk_sim_current wa_inner_version; do
    echo "$k=$(nv get $k 2>/dev/null)"
done
exit 0
