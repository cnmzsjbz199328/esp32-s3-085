# S3 首次上板证据（2026-12-12）

## S1 身份、备份、烧录与运行（E2）

用户重新接入后，本轮唯一 USB 目标为 `/dev/cu.usbmodem21201`，无其他串口占用。
`chip-id` 确认 ESP32-S3-PICO-1 (LGA56) rev v0.2，STA MAC `10:51:db:39:7f:60`，
内置 Flash 8 MB / PSRAM 8 MB。非 C6。证据 `logs/s1_20261212_connected/chip-id.txt`。
本仓库基线 main@b502d4e；C6 feat/miniapp-platform@a0bd222（仅原有 AGENTS.md 未跟踪）。

先读完整 0x800000 字节，备份成功退出码 0：
`build/backup/s3_first_1051db397f60/flash_8MB.bin`（git ignored）。
SHA-256 `4a1defc3ecff84a62cde389c1ab2d46b63ccd04cce8169a631e004e8e1b0ac1e`。
记录在 `logs/s1_20261212_connected/backup.txt` 与 `backup-sha256.txt`；备份原文不提交。
本轮未运行可选 esp32_test，自有固件直接安装。

烧录前 app 与 merged 均 `image-info` 确认 Chip ID 9、有效校验。
用户“设备已接入，可以烧录测试”及本轮“继续，已经接入”授权范围内执行首次安装：
`esptool --chip esp32s3 --port /dev/cu.usbmodem21201 write-flash 0x0 build/StarRelayS3/StarRelayS3.ino.merged.bin`。

**失败保留**：写入完整 8 MB 后，在 `Verifying written data` 阶段，执行者过早启动
另一个串口读取，读到了烧录通信字节。该读取已关闭；烧录命令最终退出码 2，
`Packet content transfer stopped`。`flash.txt` 和 `boot-info.log` 原样保留；
后者为争用时的二进制数据，不能当启动证据。

没有重复写入。待原进程退出并确认无占用后，独立执行只读
`verify-flash 0x0 build/StarRelayS3/StarRelayS3.ino.merged.bin`：
**Verification successful (digest matched)，退出码 0**。
证据 `verify-after-contention.txt`。之后才独占串口读取 `:info` / `:keys` / `m`。

`info-after-verify.log`：ESP32-S3，Flash 8 388 608 B，PSRAM 8 388 608 B，
配置 v2/bbbdba54、协议 1.0、fw 0.1.0；KEY/BOOT/PWR 空闲均 0。
free 284 988 B，最大块 237 556 B，最低 282 752 B，PSRAM free 8 353 032 B。
这是固件运行证据；未捕获复位早期完整 BOOT 日志，不编造启动耗时。

| 本轮烧录版本 | SHA-256 |
|---|---|
| S3 app，1 047 040 B | a9615348ae45cd8ea6437f6dd39e230970c28bbf513fcbfac82e269d8749843b |
| S3 merged，8 388 608 B | d9a0b636d51b80574acc6434e814e25e6209b1c1758bfe68638e921602242241 |
| 两端共享核心树 | dadf6913790504a26885ccdea2087887989f272ecb51d2e18d21e521ee3b75d1 |

C6 本轮未出现、未重刷；新构建 app `06e05ca1…e735d5`，历史板上 r5
`306319bf…7d9178`，仍以 04 和 C6 43 的全哈希为准。26 文件与 C6 一致。

## S2 硬件层

- PSRAM/Flash 8 MB：E2 已确认。
- 三键空闲值 0：E2 已确认；逐键按下与手感待验。
- `:lcdcal` 命令成功，画布截图 `logs/s2_20261212_connected/lcdcal-canvas.png`；
  截图只能证明画布，物理四边/反色仍待用户确认。
- 灯 marker 0–7/颜色、PWR 长按与电池锁存待验，board.h 参数与信心标记暂不改。
- 输入余量显式 setInputDelayMs(70)，本轮 S3LOBBY 也读回 70 ms。
  实测 render_max 1.481 ms、flush_max 8.261 ms；LED show 本轮最大 1.678 ms。
  估算 5 ms 首次轮询 + 25 ms 去抖 + 5 ms 调度量化 +
  (1.481+8.261+1.678+5) ms 一轮最坏观测耗时，约 51.4 ms，70 ms 留约 18.6 ms。
  这是观测条件下的估算，不是硬实时上界；未做 RF 干扰调度测试，实体窗口末端手感待验。
- 前台 serial_capture 实机收发通过（logs/s2_capture_20261212），控制线初始化已与
  C6 工具一致，并启用串口独占；不会自动轮询。测试结束恢复 LCD 校准图。
- 物理 LCD/逐键/LED/PWR 确认请求已发给用户，尚未回复；不提升 board.h 标记。

## S3 与 S4

### S3 单板功能结果（E2）

首次 single_board.py 因未解析引用软链接，导入 C6 模块时找不到 serial_screenshot，
尚未打开串口就失败。保留 logs/s3_practice_20261212_first-result.txt；修正为
加载 coop_peer.py 的 resolve() 真实路径，检查依赖路径有效后，新目录执行一次。
没有改共享源码或重刷固件。

logs/s3_practice_20261212_pathfix/{serial.log,results.json,summary.json}：

| 组合 | 设备通关时间 | 成绩口径 |
|---|---|---|
| RELAY swap 0 | 15 948 ms | practice |
| RELAY swap 1 | 16 012 ms | practice |
| BRIDGE swap 0 | 39 465 ms | practice |
| BRIDGE swap 1 | 39 434 ms | practice |

每局都重新建立练习会话，S3LOBBY 确认关卡与 swap、fw=s3-0.1.0；
104 个 CPF 窗口，四页序号分别 0–14、0–14、0–36、0–36，无缺口。
全窗口最低 29.56 FPS；未暂停 playing 的 57 窗口最低 29.91 FPS。
没有 BOOT/panic/rst 行，没有 duo 成绩；练习中设备均为客户端（host=0），
板内机器人为主控，这不是两块实体板。
练习退出 free 280 496 B、max_alloc 233 460 B、min_free 280 104 B。

USB 对端原命令 `../esp32-c6/Desk/tools/coop_peer.py --port /dev/cu.usbmodem21201 run OUT`：
logs/s3_usb_peer_20261212_first/，**27/27，通过，退出码 0**。
包括 DISCOVER、7 类畸形包计数、配置/版本拒绝、设备为主控的大堂与
PREPARE/READY/COMMIT、重复/旧 epoch 丢弃、静默 3 s 断链暂停、恢复、BYE、无测试成绩。
USB 注入只代表 E2 测试链路，不代表 RF 接收或主控完成整关。

补充 logs/s3_smoke_20261212/（含执行源码 scenario.py）：9/9 通过，退出码 0。
注入 B 暂停/电量保持/双方准备继续/B 持续 1 s 退出；真实无线初始化并借出信道 6，
退出后 radio off。没有无线对端，不声称空中收包成功。
最后一次退出 free 262 356 B、max_alloc 188 404 B、min_free 232 040 B；
首次初始化无线会分配驱动内存，这些不同阶段快照不用于宣称无泄漏。
会话累计 hash 0/498（0 不一致），sync=0；link_lost=1 是 USB 故障场景预期值，
重传与 decode 计数也包含注入故障，原样保留。

模拟/练习/autoplay/USB peer 均非双机。
S4 工具与 41 七步执行单见 03；只有一块 USB 设备，不具备真实双机证据。
