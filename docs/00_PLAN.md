# 00 · Star Relay S3 端：开发计划（P6 准备）

> 最新：已批准的 UX/桌面优化已实施并烧录两端，配置 v3；真实无线流程已有观察，完整真人验收仍待。见 [07 实施计划](07_IMPLEMENTATION_PLAN.md)、[08 当前证据](08_UX_IMPLEMENTATION_EVIDENCE.md)。下文保留初版阶段计划。

日期：2026-12-12。状态：S0 完成（E1：S3 目标编译通过）。S3 已识别、8 MB 备份完成，自有镜像首次写入后独立读回校验通过（E2）；S3 四组合练习与 USB peer 27/27 通过（E2），S2 物理验收与 S4 双机待验。首次上板证据见 [05](05_DEVICE_EVIDENCE.md)。执行单见 [03](03_BENCH_RUNBOOK.md)，本轮证据见 [04](04_EVIDENCE.md)。

用户决定（2026-12-12）：S3 固件**只做 CO-OP 的精简版**，并**以 C6 项目代码为基础**，不另起炉灶；两块板除芯片外应基本相同（灯的排布按与 C6 相同处理，上板确认）。

## 1. 目标与边界

让 Waveshare ESP32-S3-LCD-0.85 与 C6 Desk 上的"双星接力 / CO-OP"联机，完成 C6 计划 40 的 P6：两块真实板子经 ESP-NOW 互相发现、邀请、两关两角色通关，并做异常与长测。

- 规范来源：C6 仓库 `Desk/docs/40`（计划）、`41`（S3 适配指南）、`42`（协议 v1.0 / 配置 v2）、`43`（C6 证据）、`44`（独立复核）。经本项目根目录的 `c6-coop-reference` 链接阅读。
- **复用 C6 代码，不在这里改。** 26 个文件原样取自 C6 `Desk/DeskOS/src`（共享核心 `core/coop`、`core/led_fx`、`core/gesture.h`、`hal/buttons`、`hal/leds`、`hal/display.h`、`ui/ui.h`、`ui/screens.h`、`ui/coop_screen.cpp`、`sys/coop_link`、`sys/net.h`、`sys/settings.h`、`sys/web.h`），来源提交与逐文件哈希见 `src/C6_SNAPSHOT.txt`；`tools/sync_core.sh` 同步，`--check` 检查漂移（构建前自动检查）。要改这些文件，先在 C6 改、提交（共享核心还要升协议/配置版本），再同步过来。
- S3 专有的只有：`hal/board.h`（沿用 C6 宏名、换 S3 的值）、`hal/display_s3.cpp`（GC9107，接口同 C6）、`ui/ui_s3.cpp`（屏幕栈与按键路由，改编自 C6 ui.cpp）、`ui/home_s3.*`、`sys/net_s3.cpp`（无线只在 co-op 时打开）、`sys/settings_s3.cpp`（只存伙伴 MAC）和主程序。不移植 DeskOS 启动器、Lua、商店、管理网页。
- 板子参数只取自 [01_BOARD_FACTS](01_BOARD_FACTS.md) 与 `src/hal/board.h`；C6 的 board.h、分区表、烧录地址、`.bin` 一律不用。
- 证据等级沿用 C6：E0 设计、E1 主机/编译、E2 单板实测、E3 连续或故障场景；模拟、练习机器人、USB 测试链路都不算双机通过。

## 2. 阶段

| 阶段 | 内容 | 完成标准 |
|---|---|---|
| S0 准备（已完成） | 参数整理、复用 C6 的 26 个文件、`c6-coop-reference`、S3 板级层与胶水代码、编译检查、主机测试入口 | 已达成：复用文件与 C6 `2ba20a0` 一致；S3 编译通过，app 1 046 944 B（3 MB 槽的 31%）、Chip ID 9、0 告警；`tools/host_tests.sh` 全过。均为 E1 |
| S1 上板基线 | 确认芯片（esptool chip-id 应为 ESP32-S3）、**先整片备份 8 MB**（板上可能是 esp32_test 固件）；可先烧 esp32_test 的 `lcd_085` 自检复核参数；再烧本项目 `StarRelayS3`（板内双会话 + 机器人，串口报告两关通关与配置哈希） | 记录端口、MAC、自检结果；`[S3CORE]` 日志显示两关通关、配置 v2 / 与 C6 相同哈希 |
| S2 硬件层 | 代码已写好、待上板：电源锁存、GC9107（Arduino_GFX，偏移 2/1 与不反色为 [REF]/[TBD]）、KEY/BOOT 两键（C6 按键驱动原样）、PWR 长按 2 s 关机、8 颗灯（GRB、按 C6 的环形映射）。`setInputDelayMs` 目前沿用 C6 的 70 ms | `:lcdcal` 四边色全为红、`:keys` 逐键、`:ledfx marker N` 逐颗与 C6 方向一致、`:info` 显示 PSRAM 8 MB；不对就改 board.h 并把标记转为本项目实测 |
| S3 co-op 单板 | co-op 服务与页面直接复用 C6；串口命令与 C6 相同 | 单板：`:coop practice` + `:coop autoplay on` 两关通关；`../esp32-c6/Desk/tools/coop_peer.py --port <S3端口> run OUT` 通过；C6 的 `Desk/test/coop_device_test.py` 中不依赖 Wi-Fi/HTTP 的步骤可复用 |
| S4 双机（C6 计划 P6） | 按 41 的 7 步验收：互相发现/邀请/拒绝、记住伙伴、两关两角色、暂停/提醒/断链/重启、干扰与异常、30 分钟 20 次进退 | 两端各自日志、两端固件与核心哈希、真人主观记录；结论回写 C6 的 43 |

## 3. 已定与待定

已定：范围 = 只做 CO-OP；代码 = 复用 C6；显示库 = Arduino_GFX（与 C6 的 co-op 页面同一套绘图代码；若 `:lcdcal` 证明 2/1 偏移不对，先调 board.h，仍不行再换 LovyanGFX 的已标定参数 0/32）。

代码中先按建议实现、仍可改：

1. **按键映射**：A = KEY（GPIO4，动作/确认，对应 C6 的 PLUS）；B = BOOT（GPIO0，下一项/暂停/准备，按住 1 s 离开，对应 C6 的 BOOT）；PWR（GPIO5）亮屏时长按 2 s 关机（同 esp32_test），不参与游戏；开机或熄屏唤醒的那一次按压不会关机，必须先松开（2026-12-13 起，见 12/13）。

待定：

2. **与 esp32_test 的 BLE 生态是否共存**：esp32_test 的 lcd_085 固件支持 Cardputer BLE 遥控（协议 v0.4）。本项目首版只做 ESP-NOW；如需在同一固件里保留 BLE，要另行评估 Wi-Fi/BLE 共存对 ESP-NOW 时延的影响。

## 4. 已知差异（相对 C6，影响适配）

| 项 | C6 | S3-LCD-0.85 |
|---|---|---|
| 屏幕 | ST7735，Arduino_GFX offset 2/3 | GC9107，GRAM 132×160（LovyanGFX 0/32 已标定；Arduino_GFX 2/1 未验） |
| 可编程键 | 2（PLUS、BOOT） | 3（KEY、BOOT、PWR） |
| 电源 | PWR 是硬件开关 | GPIO2 软件锁存，必须开机第一句拉高 |
| 灯 | 8 颗绕屏一圈，RGB，LED 0 在 9 点钟顺时针 | 8 颗，GRB，排布与方向待确认 |
| SD | 与屏幕共用 SPI2 | 独立 SDIO |
| 内存 | 无 PSRAM | 8 MB PSRAM |
| 无线 | Wi-Fi 6 + BLE + 802.15.4 | Wi-Fi 4 + BLE；ESP-NOW 互通 |

## 5. P6 前需要在 C6 仓库处理的事

2026-12-12 已处理（E1）：C6 提交 7627f3f，COOP_BOARD_TAG 默认 c6，S3 构建传 s3；搜索页识别标签。以下保留原问题背景。

- **固件标签前缀写死为 `c6-`**：复用的 `sys/coop_link.cpp` 用 `"c6-%s"` 拼 Hello 的 fw 字段，S3 会自称 `c6-s3-0.1.0`，C6 搜索页按前缀把它显示成 "C6"。fw 只用于追踪、不参与兼容判断，所以不影响联机，但会误导。应在 C6 侧改成按板子提供的标签（例如编译期宏，默认 `c6`），提交后同步过来，S3 构建传 `s3`。
- 搜索页对非 C6 设备显示 "S3?"，可在同一改动里改成按标签显示。

## 6. 同步与追踪

- 每次构建记录：本项目提交、`src/C6_SNAPSHOT.txt` 中的 C6 提交与哈希、配置版本/哈希、app 镜像哈希。
- C6 核心有变化：在本项目运行 `bash tools/sync_core.sh`，重建两端并重跑主机测试与关键设备检查。
- `c6-coop-reference` 是同一台电脑上的相对软链接（指向 `../esp32-c6/Desk/coop_handoff`）；换电脑后它可能失效，构建只依赖快照，不依赖链接。
