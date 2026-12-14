# 构建说明（Linux / WSL + Zig 0.17.1 跨平台可用）

目标：ARMv7、软浮点、Linux 3.4 内核、uClibc 设备。为绕开 uClibc 工具链依赖，这里用 Zig 自带 clang 生成
**静态 musl** 可执行文件（内置 sqlite 与 mbedTLS 子集）。

## 0. 准备

1. 上游源码（GPL-3.0）：`https://github.com/a8ec29b/zxic-chnct-ims`，本仓库基于 `master` 的
   `4d618c08ff3b1e207bc3c417bbdc287cb2e698f5`。
   ```sh
   git clone https://github.com/a8ec29b/zxic-chnct-ims.git
   cd zxic-chnct-ims && git checkout 4d618c08ff3b1e207bc3c417bbdc287cb2e698f5
   git submodule update --init --recursive
   ```
2. 把本仓库 `src-mods/` 里的文件复制覆盖到上游源码树对应位置：
   `src/*.c src/*.h -> zxic-chnct-ims/src/`，`tools/smsnotify.c -> zxic-chnct-ims/tools/`。
3. SQLite amalgamation（`sqlite3.c` / `sqlite3.h`，本项目用 3.38.2，公共领域），放到任意目录如 `/tmp/sqlite`。
4. Zig 0.17.1（或可用的新版本），设置可写缓存目录：
   ```sh
   export ZIG_GLOBAL_CACHE_DIR=$HOME/.cache/zig
   export ZIG_LOCAL_CACHE_DIR=$HOME/.cache/zig-local
   ```

> 上游 `Makefile` 的 ARM 目标使用 uClibc 交叉工具链，本仓库改为下面的 Zig 命令；改动文件不依赖 `compat/dlfcn.h`，
> 不需要 `-Icompat`。

## 1. 编译 zxct-ims.arm（IMS 主程序）

```sh
ZIG=zig
SRC=.
SQLITE=/tmp/sqlite
CRYPTO="third_party/mbedtls/library/md.c third_party/mbedtls/library/md5.c \
third_party/mbedtls/library/sha1.c third_party/mbedtls/library/platform_util.c \
third_party/mbedtls/library/base64.c third_party/mbedtls/library/constant_time.c"

$ZIG cc -target arm-linux-musleabi -static -Oz -std=c99 \
  -Isrc -Ithird_party/mbedtls/include -Ithird_party/mbedtls/library -I$SQLITE \
  '-DMBEDTLS_CONFIG_FILE="zxct_mbedtls_config.h"' \
  -o build/zxct-ims.arm \
  src/*.c $CRYPTO $SQLITE/sqlite3.c
```

生成的前端注入脚本头 `webpatch-script.h`：本改动里 `webpatch_apply` 不再使用（配置 `webinject=0`），但源文件仍需该头：
由上游 `src/webpatch.js` 逐行转义生成（每行转义 `\` 与 `"`，包成 C 字符串行）。可用：

```sh
python3 - <<'PY'
lines = open('src/webpatch.js', encoding='utf-8').read().splitlines()
with open('src/webpatch-script.h', 'w', encoding='utf-8', newline='\n') as f:
    for l in lines:
        f.write('"' + l.replace('\\', '\\\\').replace('"', '\\"') + '\\n"\n')
PY
```

压缩（部署用 `gzip -n`，无文件名/时间戳）：
```sh
gzip -n -9 -c build/zxct-ims.arm > build/zxct-ims.arm.gz
```

## 2. 编译 smsnotify.arm（设备端 webhook 推送）

`tools/smsnotify.c` 需要完整的 mbedTLS 3.6.x 库 + PSA 初始化（TLS 1.3），并自定义熵源（内核 3.4 无 getrandom）：

```sh
MB=third_party/mbedtls
$ZIG cc -target arm-linux-musleabi -static -Os -Wl,--strip-all -std=c99 \
  -DMBEDTLS_ENTROPY_HARDWARE_ALT -DMBEDTLS_NO_PLATFORM_ENTROPY \
  -I$MB/include -I$MB/library \
  -o build/smsnotify.arm tools/smsnotify.c $MB/library/*.c
```

- `smsnotify.c` 内实现了 `mbedtls_hardware_poll()`（读 `/dev/urandom`），并在使用 TLS 前调用 `psa_crypto_init()`。
- 证书校验为 `VERIFY_NONE`，仅适合可信网络；如需校验请自行配置 mbedTLS CA 链。

## 3. 目标设备运行环境备注

- 设备：22MB RAM、tmpfs `/tmp`、userdata（jffs2）约 3.2MB；`/etc_rw/sms.db` 实为 `/mnt/userdata/etc_rw/sms.db`。
- AT 通道由 mWiFi `at_cond`（`:2048`）提供；IMS API 绑定 `br0` 的 `192.168.0.1:18765`（`SO_BINDTODEVICE`），
  所以**设备本机无法用 192.168.0.1 访问自己的 API**，浏览器通过局域网访问正常。
- `/mnt/userdata/smsims/smsims.conf` 示例：
  ```
  operators=telecom
  sms_db=/etc_rw/sms.db
  api_port=18765
  webinject=0
  api_token=<自行生成，勿提交到仓库>
  ```
