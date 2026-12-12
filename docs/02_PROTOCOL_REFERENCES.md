# 02 · 协议参考

日期：2026-12-12。

## 1. 双星接力联机协议（本项目要实现的）

权威文档：C6 仓库 `Desk/docs/42_COOP_PROTOCOL.md`（经 `c6-coop-reference/C6_DOCS/42_COOP_PROTOCOL.md` 阅读）。要点：

- ESP-NOW v1，单帧 ≤ 250 B，显式小端；24 B 包头（magic `53 52`、协议 1.0、类型、session、epoch、seq、ack、可靠 ID、tick）。
- 发现用广播，会话内单播到对方 STA MAC；固定信道 6；v1 不加密。
- 握手比对游戏 ID、配置版本与哈希（当前配置 v2，`bbbdba54`，含会话时序常量）、能力位；不符即明确拒绝。
- 主控 = 双方 STA MAC 较小者，与芯片型号无关；角色由大厅"先手"决定，两台都实现两种角色。
- 输入余量（按键边沿到进入会话的最坏延迟）每台设备自己设定（`Session::setInputDelayMs`），不参与握手；S3 按自己的去抖与 loop 周期估算。
- 黄金字节样例：C6 仓库 `Desk/test/fixtures/coop/golden_v1.txt`（不在交接包链接范围内；`tools/host_tests.sh` 经链接找到 C6 仓库后运行）。

## 2. esp32_test 的 BLE 生态协议（同一块板上已有的另一套协议）

来源：esp32_test `docs/BLE_PROTOCOL_V0_1.md`…`V0_3.md`、`lib/ecosystem_protocol/ecosystem_protocol.h`（v0.4 扩展只在头文件和回归记录里，没有单独的 v0.4 文档）。用途：M5Stack Cardputer 作为 BLE 中心，遥控各块 Waveshare 板。

| 项 | 值 |
|---|---|
| 服务 UUID | `7e0d0001-7b83-4b74-9d5c-6b5851120001`；INFO `…0002`、COMMAND `…0003`、RESPONSE `…0004`、STATE `…0005` |
| 消息 | JSON 请求/响应（`v`、`rid`、`op`），上限 256 B |
| 操作 | v0.2 只读：`sys.ping`、`sys.info`、`state.get`；v0.3：`ui.message`、`display.clear`、`led.set`、`device.reboot`、`device.poweroff`、`ota.version_check`；v0.4：`input.key`、`input.text`、`input.imu`、`config.wifi.set/clear`、`config.volume.set`、`config.brightness.set` |
| 能力名 | `display`、`led.rgb`、`audio.out/in`、`storage.sd`、`battery`、`wifi`；v0.4：`input.remote.key/text/imu`、`config.wifi/volume/brightness`、`ui.nav`、`app.demo` |
| 错误码 | `OK`、`BAD_REQUEST`、`UNKNOWN_COMMAND`、`UNSUPPORTED`；校验顺序：包结构 → 参数 → 能力 |
| 原则 | 命令表达意图，不传按键扫描码（`input.key` 是受能力约束的例外） |
| lcd_085 现状 | BLE v0.4 回归 PASS（esp32_test `baseline/BLE_PROTOCOL_V0_4_LCD_085_REGRESSION_20260816.md`） |

与本项目的关系：两套协议互不相干（BLE GATT/JSON vs ESP-NOW 二进制）。首版 S3 固件只做 ESP-NOW。将来若要让 Cardputer 通过 BLE 控制 co-op（例如远程开局），应作为 esp32_test 协议的新能力，经 esp32_test 的流程扩展，而不是改 co-op 线格式；同一固件同时开 BLE 与 ESP-NOW 前要测共存时延。
