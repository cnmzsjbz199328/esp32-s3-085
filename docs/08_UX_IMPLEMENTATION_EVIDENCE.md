# 已批准 UX 优化：实现与烧录证据

2026-12-12（Australia/Adelaide）。实现计划：[07](07_IMPLEMENTATION_PLAN.md)；已批准方案：[06](06_UX_VISUAL_OPTIMIZATION_PROPOSAL.md)。
**已完成两端实现、编译与增量烧录，S3 桌面/单板功能已获 E2，真实无线流程关键项已有 E2 观察。没有宣告 P6/真人两关验收通过。**

## 1. 实现与代码归属

- C6 `feat/miniapp-platform`：`8847aa5` 添加主控旅程、直接配对和像素场景；`f730618` 补 session 日志与重玩文案。两次修改均先独立提交，再 sync S3；从未在 S3 修改共享副本。
- S3：`486ed87` 实施计划；`c4d000a` 两入口桌面、持久化设置、Wi-Fi 管理、原生画面同步；`6412ea9` 同步最终日志/文案并更新测试配置。
- 新增共享 `ui/coop_art.h`，由 C6 编写并提交，复用文件从 26 增为 27；逐项 SHA 见 `src/C6_SNAPSHOT.txt`。S3 `tools/sync_core.sh --check` 防漂移。
- 共享核心变更走 42：协议格式仍 1.0，**配置 v3 / 9ed99135**；旧 v2/r5 会明确拒绝握手。核心树 SHA-256 `389f6731d1cd9acf40f6bc003c96197eb3c64348cc1a71a9dcab07f305004308`。
- 产品流程：GAMES 直接搜索；新伙伴确认即开始意愿；已记住伙伴在双方打开游戏后由较小 MAC 邀请；双方时钟/准备到位后倒计时。关卡结束等待双方 A 继续；主控选择 RELAY→BRIDGE，重玩交换先手。暂停/断链不代替玩家准备。一次 B 长按退出到调用者。
- 诊断 `:coop practice` / `serial` 保持手动选关；`:coop journey` 是板内旅程测试入口；所有机器人/autoplay/USB 对端均不计真人双机通过。
- 原生画面：可辨轮廓的青/琥珀角色、八格能量、窗口内接球框、短反馈、机械桥/预告、单主操作。`tools/pixel_preview.cpp` 用生产绘制函数导出 [128×128 研究帧](design/star-relay-v2/native/README.md)，不是缩放 AI 大图；最终完整页面以本文实机截图为准。
- S3 两入口 GAMES/SETTINGS；设置包括 Wi-Fi、显示、灯环、设备/忘记伙伴/重启确认。亮度/灯限/熄屏时间以单个 NVS blob 保存，读取缓存避免逐帧访问 NVS。
- S3 Wi-Fi：保存凭据的 STA、用户主动启动的密码 AP、本地配置表单、CSRF token、只在 AP 接口受理配置、联网成功才保存凭据、不记录密码；借出/归还无线后恢复原策略，不因无凭据强开 AP。
- S3 熄屏：默认 600 s，可调整；背光归零、LED 清暗；第一次按键仅唤醒。游戏/配网中保持亮屏。没有新增浅睡；GPIO2 锁存和 PWR 2 s 规则不变。

## 2. 基线、备份、烧录

初始 S3 main@19e0103，C6 feat/miniapp-platform@a758cd7；C6 原有未跟踪 AGENTS.md 一直保留。工具链保持 Arduino CLI 1.6.0、ESP32 core 3.3.11、esptool 5.7.0；C6 原 custom SDK，S3 stock S3 SDK。没有推送或创建远端。

| 设备 | 本轮身份与端口 | 已读回基线 |
|---|---|---|
| S3 | ESP32-S3-PICO-1 rev v0.2，10:51:db:39:7f:60，/dev/cu.usbmodem21201 | 旧 app a9615348…49843b，与之前 S3 镜像逐字节哈希一致 |
| C6 | ESP32-C6FH8 rev v0.2，b0:a6:04:8a:ce:dc，/dev/cu.usbmodem211301 | r5 app 306319bf…7d9178，已从板上备份确认，非沿用历史假设 |

两块板先完整读取 8 388 608 B 到 `build/backup/ux_v2_{s3,c6}/flash_8MB.bin`（git ignored）。备份 hash、旧 app hash、逐分区及新镜像 hash 在 `logs/ux_v2/device/preflash-manifest.json`；密码/NVS 原文没有提交。
两端板上分区表均与各自新构建逐字节一致。S3 app0 槽 0x330000；C6 app0 槽 0x280000，均位于各自 0x10000。未采用 C6 分区或镜像烧 S3。

首次更新仅写各自 otadata（通用工具链 boot_app0 数据）与 app0，保留 NVS/appfs/spiffs/app1。第二构建 r2 只补 session 日志与重玩文字，核心未变，随后仅写 app0。四次写入命令全部退出 0、Hash of data verified；没有整片擦除、未用 merged 做日常升级。

| 当前板上最终 r2 | app 大小 / Chip ID | SHA-256 |
|---|---|---|
| S3 fw 0.2.0 | 1 106 592 B / 9 | 965d5324c478ca1a1e20ff71d07467242fa2e26209dc4a0031370be64e16f5dd |
| C6 fw 0.1.0、co-op cfg3 | 1 949 728 B / 13 | 9505573df0a764f4c1edca25eb9dbd61a33938c862170e5ed852bdd34f122689 |

构建目录：S3 `build/StarRelayS3-ux-v2-r2`；C6 `../esp32-c6/build/DeskOS-ux-v2-r2`。镜像 image-info 和写入日志分别在 `logs/ux_v2/device/*-image-info-r2.txt`、`*-flash-{first,r2}.txt`。
第一构建 r1（同一核心，日志/结算文字修订前）S3 app SHA `679465ae94048cd333be1da23e1f29fb629f83cb8b5d6eb8261f3c70f7abbffe`；C6 `63106d895b42601cb3d8fd0ee920631ed2bc6f4ad07395ef1929a0b72fe17064`。下表明确区分 r1 与最终 r2。

## 3. 验证与证据等级

| 范围 | 结果 | 证据（本仓库根目录） |
|---|---|---|
| E1 全套 host（r1/r2 相同核心） | 全过；session 390 项，含单人继续不启动/双人推进/两关顺序/重玩换先手；原故障矩阵继续通过 | logs/ux_v2/core-host-first.txt |
| E1 独立黄金字节 | 15 正 + 7 负，0 失败；格式未变 | logs/ux_v2/golden-first.txt |
| E1 两端构建/目标 | r1/r2 均通过，Chip ID 各为 9/13；S3 无 warning 行；C6 r1 全量编译有 FastLED PARLIO sample_edge 废弃 API 警告 3 行，不隐藏、不修改第三方库 | logs/ux_v2/{s3,c6}-build-{first,r2}.txt；完整 compile.log 留各自忽略 build 目录 |
| E1 原生美术 | 生产 art helper 的宿主后端 UBSan 导出六张原生帧，无额外固件全屏缓存 | tools/pixel_preview.cpp、docs/design/star-relay-v2/native/ |
| E2 S3 桌面（r1） | 17/17：首页/设置导航、亮度保存/拒绝非法值、重启保持、真实背光0、第一次A仅唤醒、AP主动开启/借出关闭/归还恢复/手动关闭不误开 | logs/ux_v2/s3-desktop-first/{scenario.py,serial.log,results.json} |
| E2 S3 四组合（r1） | 26/26；RELAY swap0/1 15 951/16 038 ms，BRIDGE swap0/1 39 409/39 421 ms；全部 practice，无 duo、无复位 | logs/ux_v2/s3-practice-four/，入口结果 s3-practice-four-result.txt |
| E2 S3 旅程（r1） | 13/13；初次自动准备，RELAY→等待 A 继续→BRIDGE→整段完成→重玩先手1；一次B回home；practice仅单板 | logs/ux_v2/s3-journey-first/{scenario.py,serial.log,results.json} |
| E2 USB 对端（r1） | S3、C6 各 27/27；只是 USB 测试，不是真无线 | logs/ux_v2/{s3,c6}-usb-peer-first/ |
| E2 C6 保留系统（r1） | smoke 11/11；原 Wi-Fi 恢复、内置 dino/plane 版本保持、Dino实际30帧/堆回收/OTA app0 运行正常 | logs/ux_v2/c6-smoke-first/serial.log；连续只读补充 c6-smoke-continuation/ |
| E2 C6 入口与退出（最终r2） | 7/7；从真实 GAMES 列表打开即借出无线，一次B返回调用者；LED回系统层。脚本改为串口检查借出期间状态，截图保存到本轮 OUT，不覆写旧截图 | logs/ux_v2/c6-entry-exit-first/ 及对应 result.txt；C6 Desk/test/coop_device_test.py |
| E2 真无线流程（最终r2） | 原脚本整体 FAIL，16 个功能断言有实际日志支持；末项帮助文字误匹配/清理错误见下节，不改判整轮为通过 | logs/ux_v2/radio-first/ |
| E2 最终运行 | 双端服务回off/idle；S3设置80/80/600；C6连回 Laban、AP off。S3曾打开AP供手机；用户随后提供凭据，USB正向配网与重启重连/游戏归还均通过，最终热点关闭且在线 | logs/ux_v2/final-status/、wifi-status-wait/ |

四组合 r1 的 104 个 CPF 窗口分为 0–14、0–14、0–36、0–36，全部连续；最低 29.56 FPS，56 个未暂停 playing 窗口最低也为 29.56；render max 2.249 ms、flush max 8.232 ms。无 BOOT/panic/rst。
旅程 r1 的 62 个 CPF 窗口 0–61 连续，最低 29.38 FPS，render max 2.436 ms、flush max 8.247 ms。截图属于旅程过程，保留窗口原值，不因截图剔除低帧窗口。
这是上述短轮次的测量，不等于长测/最终 r2 的全场景帧率验收。

## 4. 最终 r2 真实 ESP-NOW：观察结论与失败保留

脚本 `logs/ux_v2/radio-first/scenario.py` 同时独占两个 USB 端口，USB 只发 UI/控制命令，没有 `:crx`、机器人或 autoplay。无线本身为真实空中收发。

观测：双向发现；拒绝后重邀；配对确认后无需大厅 ready 点击即倒计时；S3 为 MAC 较小的主控；双方暂停/电量保持/只一人准备不恢复/共同准备恢复；C6一次B长按退出、S3收到BYE；双方记住伙伴后重新进入，自动再连；退出后 C6 192.168.0.108、Laban、AP off。

双方共同 session `1718555152`，首次开局 epoch2、暂停epoch3、恢复epoch4；重连为新的 session `978135348`，epoch2。两端各自 status 原文都包含相同 session/epoch。C6 RTT 观测约5–10 ms；每端rx_queued均增长，非仅广播发送。此次没有完整两关真人通关，不生成 duo 成绩。

**原轮失败不改写**：第17项用宽泛子串 `autoplay on`，命中 C6 启动帮助行 `autoplay on|off`，误判为开启测试机器人，因此脚本 exit1。随后 finally 关闭第一个端口后，第二个端口清理仍 pump 所有端口，引发 PortNotOpenError，未写 results.json。原日志、脚本、结果、异常全部保留，未自动重跑。

非侵入式核查原文 `independent-log-audit.json`：实际 `[COOP] autoplay on ...` 行=0，`[COOP] result ... record=duo` 行=0；16条功能PASS分别有原始串口证据。只对这些观察负责，不将原轮包装为17/17；清理完成状态另由 final-status 双端重新读取确认。

截图（r1画面与最终r2相同，唯重玩页中间短文案已由 A CONTINUE 修为 A REPLAY）：

- [S3 首页](../logs/ux_v2/s3-desktop-first/home.png)、[设置](../logs/ux_v2/s3-desktop-first/settings.png)、[显示设置](../logs/ux_v2/s3-desktop-first/display.png)。
- [RELAY](../logs/ux_v2/s3-journey-first/relay-playing.png)、[BRIDGE](../logs/ux_v2/s3-journey-first/bridge-playing.png)、[下一关确认](../logs/ux_v2/s3-journey-first/relay-clear-continue.png)、[整段完成](../logs/ux_v2/s3-journey-first/journey-complete.png)。
- 最终 r2 [S3暂停](../logs/ux_v2/radio-first/s3/paused.png)、[C6暂停](../logs/ux_v2/radio-first/c6/paused.png)。

## 5. 仍待验的具体项

- S3 手机网页配网表单的真实提交仍待验（用户本轮不方便手机操作）。用户随后主动提供 Wi-Fi 凭据，已通过 USB 正向配置 Laban、获得 IP、重启重连与游戏归还恢复，见下节；不能把 USB 路径当成手机网页路径通过。
- LCD四边/不反色、KEY/BOOT/PWR逐键、LED方向/GRB、实体手感/观感与电池 PWR 关机仍待用户。本轮没有调整 board.h 或提升这些信心标签。
- 2026-12-15 补记：PWR 的规则与实现已在电源体验一轮改变（非阻塞状态机、开机/唤醒按压不关机、USB 下松手后重新锁存），证据见 [13](13_POWER_UX_EVIDENCE.md)；USB 下的 PWR 按法已由用户目视确认，电池下关机仍待用户。上面“PWR 2 s 规则不变”一句描述的是当时的版本。
- 真人两关两先手完整通关、真实掉电/重启/隔墙/干扰与 30min/20次双机稳定性仍待验；按用户要求本轮不强做长测。
- 光看截图与自动注入不能签认玩家体验。旧 r5 已被配置 v3 新固件替换；两端若回滚必须一起使用同配置。

配网前交接截图：[S3 GAMES 首页（r2，尚未配置Wi-Fi时）](../logs/ux_v2/operator-handoff/s3-home-final-r2.png)。之后用户提供凭据，最新在线截图见下节。

## 6. 用户提供凭据后的正向 Wi-Fi 检查（最终r2，E2）

用户先延期手机操作，随后主动提供 Laban 凭据；只经一次性 USB 写入，刻意绕过会记录
命令的 Dev.send，不保存包含密码的脚本、命令原文或截图。串口仅记录“credentials supplied;
payload omitted”，密码本身未回显。未新增固件或重新烧录。

`logs/ux_v2/wifi-positive-first/{serial.log,results.json}`：**8/8，退出0**。
实际 STA 成功，IP `192.168.0.111`、AP off；重启后从 NVS 自动连回；进入游戏时
lent=1/online=0；退出后 saved STA 恢复、AP=0/lent=0/online=1。
最终设置80/80/600，留在 GAMES 首页，Wi-Fi 图标反映在线。
最新截图：[S3 在线首页](../logs/ux_v2/wifi-positive-first/home-online.png)。
手机 AP 表单的浏览器交互仍待验；USB正向联网不能替代该入口的实测。
