# 适配记录（脱敏）

测试机型：中兴微方案随身 Wi-Fi（华硕 a豆早期版 d623+，固件 `M2FW1.0_RBC_ZY_HTTP_SL_V01.01.02P42U28_01`），
已刷第三方「完全后台 + adol 美化前端」。设备参数：ARMv7 软浮点、uClibc 0.9.33.2、Linux 3.4、RAM 22MB、
rootfs 约 7MB、userdata（jffs2）约 3.2MB。

## 设备初始状态与问题

- 电信卡无法收发短信（固件没有用户态 IMS 短信栈）；联通/移动卡原本也不可用短信转发。
- 原厂 `goahead` 不提供 `/goform/goform_set_cmd_process`（404），`libatutils.so` 无 `send_app_req`，
  `sms_data_total` 等短信命令返回空；AT 实际可用的是 mWiFi `at_cond`（`127.0.0.1:2048`）。
- 第三方前端（adol）的短信页请求 `cmd=sms_data_total` 缺参数 → 列表恒空；发送走原厂 CS 通道 → 电信失败；
  「标记已读/删除/清空」所调 goform 在本固件不生效；推送在浏览器直连钉钉等接口被 CORS 拦截；
  前端只读浏览器 localStorage，与设备端实际转发配置（`sms_webhook.json`）不一致。

## 解决方案（对应本仓库文件）

| 问题 | 解决 |
| --- | --- |
| AT 通道 | `src/at_http.c` 全量改写为 at_cond GET + `X-AT-Console: 1`；`src/usim.c` 等无需改动 |
| 交叉编译 | Zig/clang 静态 musl，内置 sqlite/mbedTLS（见 BUILD.md） |
| 短信列表空白 | 前端补丁把查询改为原厂完整参数（不带 multi_data） |
| IMS 发送 | 前端发送改调 `/send`；IMS 未注册回落原厂 `SEND_SMS` |
| 时区差 8 小时 | `start.sh` 加 `export TZ=CST-8` |
| 钉钉等无法推送 | 新增 `smsnotify.arm` 设备端 TLS POST；收到短信自动推送；测试按钮调 `/notify_test` |
| 首页状态 | `/sysinfo` + `index.html` 注入内存/存储卡片（只在首页），`--sysinfo` CLI |
| 转发状态不一致 | `beta.sh` 增加 `sms_webhook.json` 软链（`kit/device/patch_beta.sh`），前端挂载时读取 `./sms_webhook.json` |
| 已读/删除无效 | 新增 `/sms_action`（`read/delete/clear`）直接改 `sms` 表和 `ims_rx_*` 表 |

## 脚本与部署（kit/）

- Windows 批处理（GBK 编码、CRLF）：`00-检查状态.bat`、`01-刷入.bat`、`02-持久化.bat`、`03-回滚.bat`、`lib.bat`；
  脚本结束 `pause`（按任意键退出）。`lib.bat` 负责找 adb、检测设备、推送、通过 `device/run.sh` 执行设备脚本、
  用 `/sbin/reboot` 重启并以 `/proc/uptime` 判断真重启、备份现场。
- 小内存机优化：推送前 `drop_caches`；安装/持久化不推备份目录；设备端 md5 比对相同文件跳过、变更文件先删后写并检查剩余空间；
  安装阶段不调用 `beta.sh install`（重启由 `adol/beta.sh boot` 重建前端 shadow）。
- 回滚只恢复前端三件套与原厂 `path_sh`，**保留短信数据库**与 adol 插件本体。

## 验证（脱敏）

- 00 状态自检、01 刷入（全量 1.5MB 载荷写入并注册成功）、02 持久化、03 回滚、回滚后再次 01 恢复：均通过。
- IMS 注册成功（`registered`），收短信入库、发短信收到 RP-ACK，钉钉设备端推送成功且与前端状态一致，
  标记已读（Tag→0）与删除（行删除）生效，首页内存/存储卡片显示正常。
- 已知限制：长短信实测覆盖有限；`smsnotify` 不校验证书；userdata 空间紧张（全量刷入前建议空闲 ≥1.8MB）。

## 注意事项

- 设备端 `smsims.conf` 的 `api_token`、`sms_webhook.json` 中的推送 token、后台密码等均为敏感信息，**不要提交**。
- 本仓库不包含第三方前端原文件，补丁脚本需要用户自行提供其设备上的原始 `app.js` / `index.html`。
