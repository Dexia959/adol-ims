# 前端补丁脚本（作用于 adol 美化前端）

这些脚本只包含**补丁逻辑**，不含前端原文件。你需要使用自己设备上的原版 `app.js` 与 `index.html`
（`/mnt/userdata/adol/` 下，未打补丁的原始版本）。

## 顺序

```bash
cp app.orig.js app.p1.js && python3 patch_app.py  app.orig.js app.p1.js
python3 patch_app2.py app.p1.js app.p2.js
python3 patch_app3.py app.p2.js app.p3.js
python3 patch_app4.py app.p3.js app.p4.js

python3 gen_index.py index.orig.html index.patched.html
```

各步作用：

| 步骤 | 作用 |
| --- | --- |
| `patch_app.py` | 短信列表改为原厂完整查询；发送优先 IMS `/send`（后台密码换 token），未注册回落原厂 CS；登录时同时向 IMS API `/auth` 取令牌 |
| `patch_app2.py` | 「测试」按钮改调设备 `/notify_test` 并回显结果；去掉浏览器直连推送（改由设备端 `smsnotify` 自动转发） |
| `patch_app3.py` | 短信页挂载时读取 `./sms_webhook.json`（设备端配置）并合并到页面状态，保证开关/渠道/token 一致 |
| `patch_app4.py` | 「标记已读 / 删除 / 清空」改调设备 `/sms_action` |
| `gen_index.py` | 在首页 `.bento-row` 注入「内存 / 用户区存储」卡片（10 秒刷新，备注含短信库大小与条数），登录页不显示 |

## 部署注意

1. 补丁依赖具体代码片段（每个脚本都会检查锚点出现且仅一次，否则退出）。前端版本不同需自行调整锚点。
2. 生成 `web.md5`：四行 `<md5>  <name>`（LF 换行），`name` 为 `index.html / app.js / app.css / favicon.ico`；
   `beta.sh` 在挂载前会按该清单校验，不一致会拒绝安装。
3. 需要 `beta.sh` 中有 `sms_webhook.json` 的软链（见 `kit/device/patch_beta.sh`，01/02 自动执行），
   否则 `./sms_webhook.json` 会 404，前端保留默认/本地配置。
4. 可用 Node 校验语法：`new (require('vm').Script)(fs.readFileSync(file,'utf8'))`。
