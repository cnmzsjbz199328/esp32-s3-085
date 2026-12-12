# S1–S4 桌面执行单

日期 2026-12-12，准备等级 E0/E1；所有硬件结果以 04_EVIDENCE.md 为准。
设备重新枚举后才能填端口；不得把文档中的历史端口当成目标。
S3 本次允许烧录；C6 重刷仍需用户单独决定。每次实际烧录前核对目标与镜像。

## S1：身份、整片备份、首次烧录

先列端口并检查占用；没有 USB 端口时，检查数据线/供电，必要时按住
BOOT 拔插 USB 后松开。不能以 /dev/cu.debug-console 代替设备端口。

以下在项目根目录执行，PORT 必须填本次枚举的 S3：
```sh
ls /dev/cu.*
PORT=/dev/cu.usbmodem实际S3端口
PY="$HOME/.venvs/esp32-c6/bin/python"
lsof "$PORT"
mkdir -p build/backup/s3_first
"$PY" -m esptool --chip esp32s3 --port "$PORT" chip-id > build/backup/s3_first/chip-id.txt 2>&1
cat build/backup/s3_first/chip-id.txt
# 先人工核对 ESP32-S3；下面仅在确认后继续。每次失败保留，不覆写旧文件。
"$PY" -m esptool --chip esp32s3 --port "$PORT" read-flash 0x0 0x800000 build/backup/s3_first/flash_8MB.bin
wc -c build/backup/s3_first/flash_8MB.bin
shasum -a 256 build/backup/s3_first/flash_8MB.bin > build/backup/s3_first/sha256.txt
git check-ignore build/backup/s3_first/flash_8MB.bin
```

必须是 8 388 608 B，读出成功并记录 MAC/芯片/备份 hash 后才能写入。
备份含 NVS 等用户数据，留在被忽略的 build/，不提交。
可选 esp32_test/lcd_085 自检应在备份后另行构建；本轮未运行。

```sh
bash tools/build.sh
"$PY" -m esptool --chip esp32s3 image-info build/StarRelayS3/StarRelayS3.ino.bin
"$PY" -m esptool --chip esp32s3 image-info build/StarRelayS3/StarRelayS3.ino.merged.bin
# 两者 Chip ID 必须为 9，Validation 有效；只用本项目生成的 S3 文件。
# 用户授权与目标核对后，首次安装：
"$PY" -m esptool --chip esp32s3 --port "$PORT" write-flash 0x0 build/StarRelayS3/StarRelayS3.ino.merged.bin
```

保存完整命令/返回码/校验日志，启动后保存 :info、m。首次 merged 写入会替换
原固件布局，备份是恢复依据。以后不得将首次安装命令当成保留数据的日常升级方案。

## S2：板级确认（需要用户在桌面观察）

```sh
"$PY" tools/serial_capture.py --s3 "$PORT" --seconds 600 logs/s2_唯一轮次
```

前台保持观察调用；stdin 输入 `s3 :info` 等，`note 描述` 记录观察，
`quit` 结束；两端原始字节各存 s3.log/c6.log，host.log 记 UTC 命令时间。
不会自动注入状态轮询，不影响自然空闲计时；无需长时间测试。

| 操作 | 必须得到的实测结果 |
|---|---|
| s3 :info | ESP32-S3，Flash / PSRAM 各 8 388 608 B，记录 STA MAC |
| s3 :lcdcal | 用户观察四边最外圈全红、内圈绿蓝黄、文字正常；截图不能证明物理偏移 |
| s3 :keys | 空闲全 0；分别按住 KEY、BOOT、PWR 时只有对应键为 1；PWR 先短按 |
| s3 :ledfx marker 0 … 7 | 每个命令逐一执行，由用户记录物理位置，预期槽 0=12点、顺时针 |
| s3 :ledfx flash ok / flash bad | 绿/红（短暂闪烁），用户确认 GRB 与亮度观感 |
| s3 :ledfx off | 停止调试灯效果 |
| PWR 持续 2 s | USB 下出现 latch released / USB powered；电池断电另列待验 |

当前 :keys 对 A/B 返回去抖稳定值，PWR 为直接 GPIO 值。
输入路径预算：≤5 ms 首次轮询 + 25 ms 去抖 + ≤5 ms 任务调度量化 +
一轮 UI render/128×128 RGB565 SPI flush/8灯 show/5 ms yield，暂按 ≤25 ms，
共约 60 ms；共享适配层显式 setInputDelayMs(70) 留约 10 ms 余量。
ui::loop 在 coopLoop 之前交付输入。此估算是 E0，需实测 [CPF] render/flush
与 loop 最坏耗时后复核；70 ms 不是实体按键手感验收。不得用注入延迟代替去抖。

参数不符只改 board.h；同步 docs/01 并附日志/用户观察才能标本项目实测。
未测不改 [REF]/[TBD]/[SAME]。

## S3：单板关键检查

先 S1/S2，关闭串口捕获工具以免占用；每次使用新的输出目录，不自动重跑失败：

```sh
"$PY" tools/single_board.py --port "$PORT" logs/s3_practice_唯一轮次
"$PY" ../esp32-c6/Desk/tools/coop_peer.py --port "$PORT" run logs/s3_usb_peer_唯一轮次
```

single_board.py 先核对芯片/内存/配置，按新会话依次跑 RELAY/BRIDGE × swap 0/1；
每局确认大厅选项、fw=s3-0.1.0、record=practice、无重启/duo。失败立即停止，
finally 退出练习并保留 results.json 与串口原文。它是新工具，当前尚未实机验证。
需在前台观察完整约 2–4 分钟，不能启动后空闲等待而挂起日志进程。

现有 C6 coop_device_test.py 依赖 HTTP、C6 首页和 screenshot 输出路径，不能整套
直接当 S3 验收；本项目脚本复用其相同的串口会话接口。USB peer 预期 27/27，
仍只是 E2 USB 测试。实践通关不算双机通过。

计划旧版的 [S3CORE] 启动自检并不存在于当前主程序；本轮采用上述显式触发、
可保留完整日志的板内双 Session 练习矩阵作为单板核心检查，不声称启动自检已运行。

## S4：真实 C6 + S3，41 的 7 步关键项

先记录两端当前读取的固件身份、MAC、配置、核心与 app hash。C6 如果保留 r5，
其搜索页会将 S3 的正确 s3- 标签显示为旧版 S3?；只是旧 UI，不影响握手。
两个端口同时捕获，禁止同时启动别的串口程序：
```sh
C6_PORT=/dev/cu.usbmodem实际C6端口
"$PY" tools/serial_capture.py --s3 "$PORT" --c6 "$C6_PORT" --seconds 900 logs/s4_唯一轮次
```

| 对应 41 步骤 | 关键动作与记录 | 本轮状态 |
|---|---|---|
| 1 基线 | 两端身份/版本/配置/镜像/core hash；仅 :coop radio 真无线，autoplay off | 待验 |
| 2 发现邀请 | 双向发现、拒绝、接受、邀请方取消；记录 MAC 对应屏显码，重进时伙伴 * | 待验 |
| 3 大厅 | 双方准备后才开始；更小 STA MAC 主控；session 一致、epoch 对应 | 待验 |
| 4 两关两先手 | 大厅 :coop level / :coop swap；真人分别准备与操作；每组合各留双方结果 | 待验 |
| 5 暂停/退出/断链 | 任一 B 暂停，双方准备继续；B 长按通知离开；伙伴重启恢复需重新接受，保留检查点 | 待验 |
| 6 异常恢复 | 实际 RF 中断/隔墙，区分 2–5 s 与 >5 s；C6 退出恢复原 Wi-Fi、不误开 AP | 待验 |
| 7 稳定/主观 | RTT、[CPF]、堆、重启数；实体手感与灯由用户签认。30 min/20次另列，用户本轮不要求长测 | 待验 |

串口命令形式为 `c6 :coop radio`、`s3 :coop radio`、`s3 :coop status` 等。
实体操作由用户执行，note 记录其结果；不能用 autoplay 追认真人双机通关。
断链试验如涉及物理重启要先让用户操作，失败与中止日志原样保留。
用双方 start/session 与 phase/epoch/本轮目录关联（不要比较裸 millis）；
结束用双方 :coop stop、:home，再查看状态/堆与 C6 Wi-Fi 恢复。
将实际结论追加回 C6 43，不覆写 §7a/§7b 或历史失败。通过关键项也不等于完成
41 的全部 P6 长测与最终人工验收。

## 配置 v3 / UX 更新后的工具

当前实现与真实无线观察见 [08](08_UX_IMPLEMENTATION_EVIDENCE.md)，旧配置 v2 镜像不再与新固件兼容。
复用清单增加 C6 ui/coop_art.h，共 27 文件；两端均须使用配置 v3/9ed99135。
可用 `tools/radio_smoke.py --s3 <当前S3端口> --c6 <当前C6端口> <新的OUT目录>`
执行不启用 autoplay/crx 的有界真实无线流程检查；仍不代替真人两关验收。
该工具由 radio-first 失败脚本修正日志匹配与关闭顺序后提取，已语法/入口检查，
未为获得全绿而再次执行整轮。原始失败轮保留；每次执行都必须使用新输出目录、前台观察。
