# NOTICE

- 本项目是 [a8ec29b/zxic-chnct-ims](https://github.com/a8ec29b/zxic-chnct-ims) 的衍生修改，上游采用 **GPL-3.0**，
  基线提交 `4d618c08ff3b1e207bc3c417bbdc287cb2e698f5`。本仓库的修改文件与脚本同样以 **GPL-3.0** 发布，
  全文见 `LICENSE`。
- 修改/新增的上游文件（位于 `src-mods/`）：
  - 重写 `src/at_http.c`（AT 改走 mWiFi `at_cond`）；
  - 新增 `src/sms_notify.c/.h`、`src/sms_sysinfo.c/.h`、`tools/smsnotify.c`；
  - 修改 `src/sms_api.c/.h`、`src/ims_runtime.c`、`src/main.c`、`src/sms_receipt.c`。
- 上游随附的第三方组件：mbedTLS（Apache-2.0）、SQLite（公共领域）、Howard Hinnant date 头文件（MIT）。
  本仓库不重复分发这些源码，构建时从上游与 SQLite 官网获取。
- `frontend-patches/` 中的脚本仅用于与设备上第三方前端（mWiFi adol 插件）互操作；本仓库**不包含**该前端的任何文件。
- 不包含：ADB 二进制、原厂固件、设备备份、短信数据库、账号/令牌等私有数据。
