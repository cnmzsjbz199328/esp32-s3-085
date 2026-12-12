# 接入前执行与待验记录（历史）

> 此文保留设备接入前的 E0/E1 状态。接入后的首次烧录、单板 E2 结果和当前待验项见 [05_DEVICE_EVIDENCE.md](05_DEVICE_EVIDENCE.md)。

2026-12-12，Australia/Adelaide。仅 E0/E1，无新增 E2/E3。
用户表示设备已接入且允许烧录测试；实际多次枚举只有 Bluetooth-Incoming-Port、
EDIFIERW820NB、debug-console，pyserial 同样未发现 USB 设备。
没有向这些非目标端口发送任何命令，也没有运行 chip-id/read-flash/write-flash。
已请求用户检查 S3 数据线/BOOT 下载模式，并单独询问 C6 重刷决定，尚未收到回复。

## 基线

- S3 main@60268a3e3802b6ef0c278ba79e970fcade67a7ba，初始工作区干净、无远端操作。
- C6 feat/miniapp-platform@325a641f6e9294fcec1ab507ccf6e7f2292d0d26；
  main@db4e5be7dfbbdeb76cd483468b1b62d89132c701。初始仅未跟踪 AGENTS.md，保留未提交。
- 已按用户顺序阅读两仓库指引、00/01/02、40/41/42/43（含 7a/7b）/44。
- arduino-cli 1.6.0；esp32 core 3.3.11；esptool 5.7.0；
  GFX 1.6.7、FastLED 3.10.10；C6 保留现有 custom SDK，S3 使用 stock S3 SDK。

## 已做

- C6 独立提交 7627f3f：适配层 Hello 标签由 COOP_BOARD_TAG 决定（默认 c6），
  搜索页识别 c6-/s3-，未知 ?；42 说明 fw 字段仅追踪。
- S3 sync 原样复用 26 文件，构建传 s3；版本字符串改为 0.1.0，Hello 为 s3-0.1.0。
- 未修改 core/coop，不改变协议 1.0 或配置 v2/bbbdba54，无需版本升级。
- 新增 S3LOBBY 诊断输出（level/swap/first/input_delay_ms），用于确认练习测试确实切换角色。
- tools/single_board.py：有界两关两先手练习、失败即停，输出独立目录与结果。
- tools/serial_capture.py：前台一端/两端捕获，分开原始日志与带 UTC 的操作记录。
- 03 为可执行 S1–S4 检查单。旧计划 [S3CORE] 启动测试不在源码中，明确以显式练习矩阵取代。
- 构建脚本从本次 S3 分区二进制读取 app 槽大小并拒绝超限；
  当前 default_8MB 实为 0x330000（3 342 336 B），此前日志写 3 145 728 B 为硬编码说明错误。
  未采用任何 C6 分区。

## E1 证据

| 路径（项目根目录） | 结果 |
|---|---|
| logs/board_tag_host_20261212.txt | C6 全套 host tests passed；wire 167/game 96/session 350；UBSan |
| logs/board_tag_golden_20261212.txt | Python 独立解码 15 正/7 负，0 失败 |
| logs/board_tag_s3_build_20261212.txt | 标签修正后的第一次构建，保留原样 |
| logs/board_tag_s3_final_build_20261212.txt | 增加 S3LOBBY 后构建，Chip ID 9、有效校验 |
| logs/board_tag_s3_partition_check_20261212.txt | 读取 S3 分区大小的最终构建检查 |
| ../esp32-c6/Desk/logs/coop_board_tag_build_20261212.txt | C6 重建，Chip ID 13，有效校验；未烧录 |

本轮模拟矩阵：100/100 通关（1 局安全暂停、6 次 sync）；突发中断 20/20
（17 局安全暂停），哈希核对分别 7588/2552，0 不一致。全部只是 E1 模拟。
Python 新工具仅 py_compile / --help 通过，设备行为待验；不声明脚本已实机通过。
两端构建均无 warning: 行。检查参数未修改后不重复跑全部主机矩阵。

## 固件与共享核心

| 项 | SHA-256 / 版本 |
|---|---|
| 共享核心树（两端相同，cat core/coop/*.h *.cpp） | dadf6913790504a26885ccdea2087887989f272ecb51d2e18d21e521ee3b75d1 |
| S3 app，1 047 040 B，Chip ID 9（本轮未烧录） | a9615348ae45cd8ea6437f6dd39e230970c28bbf513fcbfac82e269d8749843b |
| C6 新 app，1 944 672 B，Chip ID 13（本轮未烧录） | 06e05ca1abc5facbe1d9f3320a85e705f2542d1971d454fdad06a64d91e735d5 |
| C6 板上 r5（历史 43 §7a，未本轮读回） | 306319bf8828f3accb52f7cfa0b87324aaea5467c22776779d6018f8447d9178 |
| 协议/配置 | 1.0 / v2，bbbdba54 |

S3 build/StarRelayS3；C6 build/DeskOS-board-tag；均留在各自忽略目录。
26 文件逐项哈希与来源提交见 firmware/StarRelayS3/src/C6_SNAPSHOT.txt。
C6 后续若仅补证据提交，源码仍为 7627f3f，与该镜像相同；镜像不是板上读回。

## 待验矩阵

| 阶段 | 本轮状态 |
|---|---|
| S1 身份、MAC、8 MB 整片备份、可选 esp32_test、自有固件首次烧录/启动 | 待验，USB 未枚举 |
| S2 PSRAM、LCD 四边、KEY/BOOT/PWR、LED marker 0–7/GRB、电源锁存 | 待验；board.h 信心标记保持不变 |
| S2 输入路径 | E0 估算约 60 ms，显式 setInputDelayMs(70)，需设备耗时复核 |
| S3 两关×两先手练习、USB peer 27项、暂停/退出 | 工具已准备，设备待验 |
| S4 41 七步骤，双端 session/epoch 日志、C6 Wi-Fi 恢复 | 待验，没有真实无线证据 |
| 实体手感、灯观感、真人两关双角色通关 | 待用户确认 |
| 30分钟/20次双机进退与电池关机 | 待验，本轮按用户意愿不做长测 |

没有失败的设备测试可记录：本轮未连接上目标，未尝试烧录，不把未执行写成通过。
没有推送、远端创建或 C6 重刷；S1–S3 尚未宣告验收完成。
