# 01 · ESP32-S3-LCD-0.85 板级参数（双星接力 S3 端）

日期：2026-12-12。来源：用户的 [esp32_test](https://github.com/cnmzsjbz199328/esp32_test) 仓库，远端最新提交 `9cb86e9`（2026-08-16，"render menu text on the physical LCD"），重点文件 `boards/lcd_085/bsp_pins.h`、`bsp_caps.h`、`docs/hardware_config.md`、`CHANGELOG.md`（板 BSP v0.12.1，成熟度 draft）、`.claude/skills/esp32-s3-lcd-085/SKILL.md`、`platformio.ini [env:lcd_085]`。

**本项目已识别并烧录 S3，Flash/PSRAM 与 USB 串口已实测（E2），物理屏幕、逐键与灯仍待用户确认。** 下表未标 [S3-OK] 的"已验证"仅指 esp32_test 在它自己那块板上验证过，不等于本项目验证过；本项目按 [00_PLAN](00_PLAN.md) S1–S2 复核。代码里取值一律用 `firmware/StarRelayS3/src/hal/board.h`，不要从本文档手抄。

标记：`[S3-OK]` 本项目实测（见 [05](05_DEVICE_EVIDENCE.md)）；`[T-OK]` esp32_test 实机验证（提交 9cb86e9）；`[REF]` 官方示例，未实测；`[DOC]` 仅文档；`[TBD]` 未知，需上板确认。

## 芯片与存储

| 项 | 值 | 标记 |
|---|---|---|
| 模组 | esptool: ESP32-S3-PICO-1 (LGA56) rev v0.2，双核 240 MHz，内置 8 MB Flash / 8 MB PSRAM | [S3-OK] |
| Flash / PSRAM | 本项目 :info 均为 8 388 608 B；ready 后 PSRAM free 8 353 032 B（与总量不同） | [S3-OK]；QIO/OPI 是构建配置 |
| 无线 | 2.4 GHz Wi-Fi b/g/n + BLE 5（**没有 C6 的 Wi-Fi 6 / 802.15.4**；ESP-NOW 在 b/g/n 下工作） | [T-OK] |
| USB | 原生 USB-Serial/JTAG，`CDCOnBoot=cdc`，本轮 /dev/cu.usbmodem21201；:info 可读 | [S3-OK] |
| Chip ID（esptool image-info） | 9（ESP32-S3）；**C6 是 13，绝不能互烧** | 文档常识 |
| 无 RESET 键 | 进下载模式：按住 BOOT → 拔插 USB → 松开 BOOT | [T-OK] |

## 显示：GC9107 128×128，四线 SPI

| 项 | 值 | 标记 |
|---|---|---|
| SCLK / MOSI / MISO | 38 / 39 / 不接 | [T-OK] |
| DC / RST / CS | 45 / 40 / 21 | [T-OK] |
| 背光 | 46，高电平亮 | [T-OK] |
| 总线 | SPI2_HOST，40 MHz（未上探） | [T-OK] |
| GRAM | 132 列 × 160 行；面板窗口 = 列 0–127、行 32–159 | [T-OK]（LovyanGFX 标定） |
| LovyanGFX 参数 | `offset_x = 0`、`offset_y = 32`、`invert = false`、BGR | [T-OK] |
| Arduino_GFX `Arduino_GC9107` 参数 | 官方示例用 offset (2,1)（该驱动 rotation 0 时 MADCTL = 0xC8，从 GRAM 另一端数） | [REF]，本项目若用 Arduino_GFX 须先用四边色标定图确认 |

C6 用的是 ST7735 + Arduino_GFX（offset 2/3）；两块屏驱动芯片不同，C6 的显示参数一个都不能沿用。

## 按键（低电平有效，INPUT_PULLUP）

| 键 | GPIO | 标记 | 说明 |
|---|---|---|---|
| BOOT | 0 | [T-OK] | 绑定引脚：上电时按住进下载模式，**不能设计成开机按住的操作**（与 C6 的 BOOT 同理） |
| KEY | 4 | [T-OK] | Waveshare 文档把 KEY/PWR 写反了（称 KEY=5），以实测为准 |
| PWR | 5 | [T-OK] | 同时是硬件开机键；esp32_test 用长按 PWR 关机（拉低锁存脚）。PWR 按下时的电平读取已实测。本项目规则（2026-12-13 起，见 [13](13_POWER_UX_EVIDENCE.md)）：让设备开机或亮屏的那次按压永远不关机，必须先松开；亮屏时按住 2 s 才关机。USB 供电下的三种按法与熄屏长按已由用户目视确认（E2）；电池下的断电手感未测 |

C6 只有两个可编程键（A=PLUS/GPIO18，B=BOOT/GPIO9）。S3 多一个 PWR。已定映射见 [00_PLAN](00_PLAN.md) §3：A=KEY、B=BOOT，PWR 亮屏时长按 2 s 关机（开机/唤醒那次按压不算）；PWR 读数已由 `:power-status raw=` 与用户按键对上。

## 电源

| 项 | 值 | 标记 |
|---|---|---|
| 电源锁存 | GPIO2 输出，**必须在 setup() 第一句拉高**，否则电池供电时松开 PWR 即断电（插 USB 时看不出来） | [T-OK]（电池供电下的断电行为 esp32_test 也未实测） |
| 电池 ADC | GPIO1（ADC1_CH0），× 3.0 | [T-OK]（官方源码系数） |
| 充电状态 | GPIO3，INPUT_PULLUP，低 = 充电中 | [T-OK]（esp32_test 列为遗留：充电检测实战未验） |

C6 没有锁存（PWR 是硬件开关），这是 S3 固件必须新增的第一件事。

S3 固件不进入浅睡。若将来加入浅睡，必须先确认 GPIO2 在睡眠中保持驱动：C6 的 SDK 打开了 `CONFIG_ESP_SLEEP_GPIO_RESET_WORKAROUND`，浅睡时把输出焊盘隔离成悬空，曾导致 C6 屏幕黑画面（见 13 的 C6-6）；Arduino 3.3.11 自带的 S3 配置未打开该选项（本轮查 sdkconfig），但对锁存脚仍应显式 `gpio_sleep_sel_dis` 或 hold，并在电池下实测。

## 灯：WS2812B × 8

| 项 | 值 | 标记 |
|---|---|---|
| 数据脚 | 48 | [T-OK] |
| 数量 | 8 | [T-OK] |
| 颜色顺序 | **GRB**（C6 是 RGB）。两块板的灯珠/走线不同，esp32_test 逐颗实测为 GRB，固件按 GRB；若上板发现红绿对调，改 board.h 一处 | [T-OK] |
| 物理排布与编号方向 | 用户判断与 C6 相同（绕屏一圈）；固件先沿用 C6 的映射：UI 槽 k → LED (k+2)%8，即 LED 0 在 9 点钟、顺时针。esp32_test 的 Motion Lights 只是把 8 颗当成一条"灯条"来用，没有记录实物几何 | [SAME] 按 C6 处理，上板第一天用 `:ledfx marker N` 确认 |

## 不需要但要知道的

| 外设 | 值 | 标记 |
|---|---|---|
| I2C（编解码器） | SDA 42 / SCL 41，400 kHz；ES8311 0x18、ES7210 0x40 | [T-OK] |
| I2S | MCLK 8、BCLK 9、LRCK 10、DOUT 12、DIN 11，功放使能 7（高开），16 kHz 全双工 | [T-OK] |
| Micro SD | **SD_MMC 4-bit**（CLK 16、CMD 15、D0–D3 17/18/13/14），不是 SPI | [T-OK] |

和 C6 不同，S3 的 SD 不与屏幕共用 SPI，C6 那条"不要 SPI.end()/第二个 SPIClass"的规矩在这里不适用；但关卡和协议不依赖 SD，本项目不会碰它。

## 构建参数（arduino-cli，esp32 core 3.3.11）

```text
esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashMode=qio,FlashSize=8M,PSRAM=opi,PartitionScheme=default_8MB
```

对应 esp32_test 的 `qio_opi` + `default_8MB.csv`（默认 1.3 MB app 区装不下）。esp32_test 自己用 PlatformIO（`espressif32@7.0.1`、LovyanGFX 1.2.26、FastLED 3.10.3、NimBLE 2.3.6）；本项目沿用 C6 的 arduino-cli + esp32 core 3.3.11，使 ESP-NOW 接口（IDF 5.5）与 C6 一致。
