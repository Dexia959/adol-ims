#!/bin/sh
# 运行 device 目录下的脚本，并把返回码写入 last-rc（供电脑端判断）
NAME=$1
if [ -z "$NAME" ]; then
    echo "usage: run.sh <script>"
    echo 2 > /tmp/ims-kit/last-rc
    exit 2
fi
rm -f /tmp/ims-kit/last-rc
sh "/tmp/ims-kit/device/$NAME"
RC=$?
echo "$RC" > /tmp/ims-kit/last-rc
exit 0
