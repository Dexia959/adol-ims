# adol-ims —— 华硕 a豆 d623+（中兴微 M2FW 固件）电信 IMS 短信适配

本仓库是一组**个人研究性质的修改与工具**，让中兴微方案的随身 Wi-Fi（测试机：华硕 a豆早期版 d623+，
固件 `M2FW1.0_RBC_ZY_HTTP_SL_V01.01.02P42U28_01`，已刷 mWiFi「完全后台 + adol 美化前端」）在**中国电信卡**下
可以收发 IMS 短信，并补上了设备端短信推送、前端状态显示、首页内存/存储卡片、短信标记已读/删除等能力。

> 基于上游开源项目 [a8ec29b/zxic-chnct-ims](https://github.com/a8ec29b/zxic-chnct-ims)（GPL-3.0）修改。
> 本仓库**不包含**上游源码、原厂固件、mWiFi 前端文件、adb 二进制与任何设备私有数据；只包含对上游的修改文件、
> 设备端/Windows 端脚本和前端补丁脚本。自行承担刷机与使用风险。

## 目录结构

```
src-mods/               对上游 zxic-chnct-ims 的修改/新增文件（按上游目录结构，覆盖到源码树即可）
  src/at_http.c         重写 AT 通道适配（原厂 goform 不存在，改走 mWiFi at_cond:2048）
  src/sms_notify.c/.h   收到短信后调用设备端 webhook 工具
  src/sms_sysinfo.c/.h  /sysinfo：内存/Flash/短信库占用
  src/sms_api.c/.h      API：/notify_test、/sysinfo、/sms_action
  src/ims_runtime.c     实现上述 API 回调
  src/main.c            --sysinfo 调试参数
  src/sms_receipt.c     入库完成后触发推送
  tools/smsnotify.c     设备端 TLS webhook 推送工具（静态 mbedTLS）
frontend-patches/       对 adol 前端 app.js / index.html 的补丁脚本（需要你自己设备的原文件）
kit/                    一键工具包脚本：Windows 批处理 + 设备端 sh（需要自行补齐 payload/）
docs/                   适配记录与构建说明
```

## 修改要点

1. **AT 通道**：该 M2FW 固件的 goahead 不提供 `/goform/goform_set_cmd_process`，`libatutils.so` 也没有 `send_app_req`。
   实际可用的 AT 通道是 mWiFi 的 `at_cond`：
   `GET http://127.0.0.1:2048/goform/goform_set_cmd_process?goformId=EXECUTE_AT_COMMAND&at_cmd=<urlencoded>`，
   需带 `X-AT-Console: 1`，返回纯文本 modem 回复，无需登录。`src/at_http.c` 全部改走该通道。
2. **静态 ARM 编译**：用 Zig（clang/LLVM）`-target arm-linux-musleabi -static` 编译，内置 sqlite 3.38.2 与 mbedTLS，
   不依赖设备 uClibc/libsqlite。构建方法见 `docs/BUILD.md`。
3. **前端短信列表修复**：原前端 `cmd=sms_data_total` 缺参数导致短信页永远为空，改为原厂完整查询
   （`page=0&data_per_page=500&mem_store=1&tags=10&order_by=order by id desc`，不带 `multi_data`）。
4. **发送改走 IMS**：优先 `POST http://<ip>:18765/send`（后台密码换 token），IMS 不可用时回落原厂 CS。
5. **设备端短信转发**：钉钉/企微/飞书/WxPusher 等接口无 CORS，浏览器直连必失败。新增 `smsnotify.arm` 从设备直接
   HTTPS POST（支持 dingtalk/bark/ntfy/wxpusher/telegram/feishu/wecom/custom），配置读
   `/mnt/userdata/adol/sms_webhook.json`，页面关闭也能推送；前端「测试」按钮改调设备 `/notify_test`。
6. **时区修复**：`start.sh` 增加 `export TZ=CST-8`（musl 默认 UTC，否则已发短信时间差 8 小时）。
7. **系统状态**：`GET /sysinfo` 与 `--sysinfo`；`index.html` 注入首页「内存 / 用户区存储」卡片（10 秒刷新，只在首页）。
8. **状态同步**：`beta.sh` 增加 `sms_webhook.json` 软链，前端短信页加载时从 `./sms_webhook.json` 读取设备端真实配置，
   开关/渠道/token 与设备端转发器一致。
9. **标记已读 / 删除 / 清空**：原厂 goform 的 `SET_MSG_READ`/`DELETE_SMS`/`ALL_DELETE_SMS` 在本固件不生效，
   改为 `POST /sms_action`（`action=read|delete|clear` + `id`，令牌鉴权）直接修改原厂 `sms` 表并清理 `ims_rx_*`。

## 使用方式

本仓库不直接包含可分发的完整工具包（缺少 mWiFi 前端文件、adb 与编译产物）。你需要：

1. 从自己的设备/原安装包取得 `adol` 前端原始 `app.js`、`index.html`、`app.css`、`favicon.ico` 与 `beta.sh`；
2. 按 `frontend-patches/README.md` 依次应用补丁并生成新的 `web.md5`；
3. 按 `docs/BUILD.md` 编译 `zxct-ims.gz` 与 `smsnotify.arm`；
4. 把 `kit/` 放到一个目录，补齐 `payload/`（上述前端文件、两个二进制、`start.sh/global.sh/hook.sh/smsims.conf`）、
   `backup/`（原厂前端备份）与 `platform-tools/adb.exe`（可选，也可用 PATH 中的 adb）；
5. 运行 `01-刷入.bat`（或参考 `kit/device/*.sh` 手动执行）；`02-持久化.bat` 在固件升级/恢复出厂后恢复，
   `03-回滚.bat` 还原到刷入前状态。

详细步骤、已验证结果与注意事项见 `docs/NOTES.md`。

## 限制与安全提示

- `smsnotify` 使用 mbedTLS 但不校验服务器证书（`VERIFY_NONE`），webhook 内容含验证码，请仅在可信网络使用或自行加 CA 校验。
- IMS API 监听 `192.168.0.1:18765`；`/send`、`/notify_test`、`/sms_action` 需要令牌（后台密码或配置令牌），
  `/status`、`/sysinfo` 免鉴权。
- 长短信（>70 字）已实现分段，仅在部分场景验证过。
- 设备 RAM 仅 22MB、userdata 约 3.2MB：脚本已按小内存优化（按需跳过、先删后写、空间检查），但仍请避免频繁全量刷入。
- 修改基于上游 GPL-3.0 代码，本仓库修改部分同样按 GPL-3.0 发布，见 `LICENSE` 与 `NOTICE.md`。

## 致谢

- [zxic-chnct-ims](https://github.com/a8ec29b/zxic-chnct-ims)（上游，GPL-3.0）
- [ims-go](https://github.com/damonto/ims-go)
- mWiFi adol 前端插件（本仓库不包含其文件，仅提供互操作补丁脚本）
