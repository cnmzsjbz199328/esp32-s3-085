# 16 第一章 “THE SPLIT” 序章与第 1、2 段：实现与证据

日期：2026-12-19。设计见 docs/15（逐段设计、草图）。本文件记录实现内容、测试、刷写，以及哪些还没有验证。

## 结论

- **已实现**：序章、第 1 段 HOLD、第 2 段 LET GO。第 3–5 段未做，通关后显示 “PART 1 CLEAR / SECTIONS 3-5 SOON”。
- **已刷到两块板**：两块板都已刷写并回读校验，真实无线握手为 config v4/2c851694。
- **真实无线检查**（USB 注入按键，无机器人）：23/23 通过。
- **尚未验证**：两人亲手玩的验收（是否好玩、屏幕是否看得清、提示是否看得懂、节奏是否合适）。这部分必须由用户和另一位玩家完成，实现者不能自己签收。

## 1 改了什么

共享核心在 C6 仓库 `../esp32-c6`，分支 `feat/coop-chapter1`，本地提交，**未推送**：

| 提交 | 内容 |
|---|---|
| 7e67d64 | 第一章序章与第 1、2 段，config v4 |
| 7474954 | 串口结果行能写出 `level=split`（原来除 RELAY 外一律写成 `bridge`） |

S3 仓库已 `tools/sync_core.sh`，`C6_SNAPSHOT.txt` 记录 c6_commit 7474954、c6_src_dirty no。S3 侧的改动尚未提交。

规则要点：

- 两人各跑一条走廊。**我的 A 键只作用于对方的走廊**：对方面前的缺口会搭起桥，对方面前的墙柱会升起墙。
- 按键在 12 个 tick（120 ms）后生效。
- 主机只按已确认的 tick 判定。
- 桥熄灭后还有 35 tick 的宽限。
- 掉下去 1.5 s 后回到最近的旗子。
- 连续掉 3 次而对方一直没按键时，自己的小人会停下来等对方，对方任何一次按键都会让它继续走。

协议与配置：

- 协议仍为 1.0，线上格式不变，golden 字节不变。
- 新增两种消息：INPUT `Hold=10`（客户端发主机）、EVENT `Hold=3`（主机发客户端）。
- config 从 v3/9ed99135 升到 v4/2c851694，v3 与 v4 的板子不能互连。
- 产品入口（`:coop open` / GAMES → CO-OP）只玩 SPLIT。RELAY、BRIDGE 仍可在诊断大厅里选。
- 详见 C6 `Desk/docs/42_COOP_PROTOCOL.md` §11 与 `43_COOP_EVIDENCE.md` §7h。

画面：

- ECHO（C6，slot 1）的画面左右镜像，两人都向中缝走。
- 对方帮我搭的桥、升的墙用对方的颜色画。
- 底部按键条写着现在该请对方做什么，例如 “HOLD A FOR NOVA”。
- LED 环：对方在为我按住键时显示对方的颜色，其余时候显示我的进度。

## 2 E1：主机测试与构建

- **C6 全部主机测试**（`run_host_tests.sh`）通过，其中：
  - `coop_game_test` 681/0，`coop_session_test` 484/0，`coop_wire_test` 167/0，`coop_art_test` 51/0。
  - 故障矩阵 100/100 通关（10% 丢包、10% 重复、0–120 ms 延迟）：其中 11 局有安全暂停，13136 次哈希比对 0 次不一致；突发丢包 20/20。
  - SPLIT 完整对局约 41.8 s 通关，180 次哈希比对 0 次不一致。
  - 迟到的按键：迟 60 ms 回退 0 次；迟 300 ms 回退 8 次、暂停 0 次；迟 900 ms 时先触发 1 次同步暂停，延迟消除后通关。
  - 一次全量运行中，与 co-op 无关的 `rt_test` 失败（sharedinit 494 s）。原因是 Mac 睡眠（pmset 显示 09:26:57 唤醒），在 caffeinate 下重跑为 176/0。
- **规则模拟**：
  - 序章 2.8 s，第 1 段 9.1 s。第 2 段在 0–1.6 s 反应延迟下为 20.0–23.8 s，均 0 次掉落。
  - 从不按键过不了关；一直按住只能过序章和第 1 段。
- **S3 `tools/host_tests.sh`**：在最终的 r3 代码上重跑，全部通过（exit 0），27 个复用文件与 C6 一致，coop 四项测试结果与上面相同，日志 `logs/chapter1_20261219/host-tests.txt`。
- **构建**：两块板都无编译警告。

| 板 | 镜像 | 大小 | Chip ID | SHA-256 |
|---|---|---|---|---|
| S3 | `build/StarRelayS3-chapter1-r3/StarRelayS3.ino.bin` | 1,121,744 B | 9 | e0d36d1bc4a37935b956fbbaca91c65dd43ae0daf70ff346882d15677ac94e42 |
| C6 | `../esp32-c6/build/DeskOS-chapter1-r3/DeskOS.ino.bin` | 1,972,704 B | 13 | a714a73eb3e6ce63c43cc990bfd543ca672018b3340d5bb3d2a4669865568f02 |

r1、r2 两版已被 r3 取代，都没有刷过。

## 3 刷写（只写 app0，0x10000）

| 板 | 刷前检查 | 8 MB 备份（SHA-256） | 刷前 app | 写入 | 独立回读 |
|---|---|---|---|---|---|
| S3 10:51:db:39:7f:60 | all_ok | `build/backup/chapter1_20261219_s3/flash_8MB.bin`（ce1ded3c…） | e71f1971…（MUSE 版本，与预期一致） | 10:15，Hash verified | e0d36d1b… 一致 |
| C6 b0:a6:04:8a:ce:dc | 第一次**失败**，第二次 all_ok | `build/backup/chapter1_20261219_c6/flash_8MB.bin`（d568a198…） | 652003e5…（与 docs/13 一致） | 18:25，Hash verified | a714a73e… 一致 |

C6 第一次失败的经过：

- 约 10:15，esptool 报 “No serial data received”，串口也没有任何输出。
- 原因：Mac 从 09:37 起处于维护睡眠，C6 收不到 USB SOF，按 docs/13 的规则熄屏后进入了浅睡。
- 当时没有写入任何内容，日志保留在 `c6-preflash-failed-asleep/`。
- 18:2x 用户按 PLUS 唤醒 C6 后重做，通过。

开机后的版本：

- S3：`fw 0.2.0, co-op protocol 1.0, config v4/2c851694`。
- C6：开始 co-op 时打印 `config=v4/2c851694 fw=c6-0.1.0`。

日志：`logs/chapter1_20261219/`，包括 `*-preflash*`、`*-write-flash.log`、`*-readback.log`、`*-build.txt`、`*-boot-info.txt`。回读得到的镜像放在 `build/readback_chapter1_20261219/`，不纳入 git。

## 4 E2：单板（S3）

`tools/single_board.py`（已改为检查 v4，并覆盖三个关卡）。对手是练习机器人，自己一方开自动操作，**不是两板证据**。

- 6/6 通关：RELAY、BRIDGE、SPLIT 各两种 swap。SPLIT 用时 41.8 s 和 41.9 s。
- 641 次哈希比对 0 次不一致，没有重启。

`s3-practice-shots/` 里是 15 张真机截图，汇总在 `sheet.png`。章节标题、桥、门、墙、“HOLD A FOR NOVA” 都按设计画出。

截图里发现一处**原有**的瑕疵：练习、测试链路的通关卡上，“PRACTICE - NOT SAVED” 比框宽。这段代码来自 9b008a2，只出现在诊断模式里，本轮没有修改。

## 5 真实无线检查（两块板，USB 注入按键）

`tools/radio_split.py`，日志在 `radio-split-r1/`（`results.json`；两块板的截图对照在 `sheet.png`）。

- 传输是真实 ESP-NOW。按键由串口注入（`d`/`u`/`b`/`B`），没有机器人、自动操作或 `:crx`。
- 检查不打到通关，所以不会产生 duo 成绩。
- 这**不是**人工两板验收：没有人看屏幕，也没有人玩。

结果：**23/23 通过**。

- 双方打印 config v4/2c851694；产品入口直接配对，进入 SPLIT 序章（level=2、seg=0）。
- S3 是主机（MAC 较小），两块板的 session 和 epoch 一致，双方都真实收到了无线包。
- 序章的三个对照：
  - 谁都不按：4 s 后仍停在序章。
  - 只有 S3 按住：3 s 后仍停在序章。S3 显示 “YOU LIT ECHO'S LAMP”，C6 上 ECHO 的灯亮成 NOVA 的颜色。
  - 两人都按住：约 3.2 s 后进入第 1 段（这个时间含轮询）。
- C6 按 B 暂停双方；只有一方按 A 不能继续；双方都按后继续，仍在序章。
- 第 1 段双方各按、松 2 次后：C6 做了 110 次哈希比对，0 次不一致；同步暂停、迟到事件、追帧、重传都是 0。
- C6 长按 B 离开，S3 收到真实的 BYE。停止后重开，记住的伙伴自动重连，session 一致。
- C6 恢复了原来的 Wi-Fi。
- 没有自动操作，没有 duo 成绩，没有重启或崩溃。

## 6 尚未完成

- **人工两板验收**（必需，实现者不能签收）：两人用实体按键从序章玩到 “PART 1 CLEAR”，并记录：
  - 是否看得懂 “HOLD A FOR X” 和 “LET GO”；
  - 第 2 段的墙与桥是否会互相冲突；
  - 宽限 35 tick 和 12 tick 的提前量手感如何；
  - 是否有人卡关或觉得太难；
  - 撕裂动画是否看得清；
  - LED 环是否有用。
- 屏幕上实际的观感（截图只能显示画布，看不到面板本身）。
- 第 3–5 段的实现（设计在 docs/15）。
- 由用户审阅 C6 的两个本地提交，以及是否推送、合并。
- `tools/radio_smoke.py` 还是 RELAY 时代的写法：用 `charge` 判断暂停时进度是否保留，在 SPLIT 中 `charge` 恒为 0，这一项会空通过。SPLIT 请用 `radio_split.py`。

## 7 回滚（两块板必须一起回滚，v3 与 v4 不能互连）

- **S3 回到 MUSE 版**：`write-flash 0x10000 build/StarRelayS3/StarRelayS3.ino.bin`（e71f1971…，本文件写成时已核对哈希）；或写回整片备份 `build/backup/chapter1_20261219_s3/flash_8MB.bin` 到 0x0。
- **S3 回到 main 的电源版**：`build/rollback-main-334ede56/StarRelayS3.ino.bin`（334ede56…）。
- **C6**：`../esp32-c6/build/usblit2/DeskOS.ino.bin`（652003e5…）写到 0x10000；或写回整片备份 `build/backup/chapter1_20261219_c6/flash_8MB.bin`。
- 刷前一律先用 `esptool image-info` 核对 Chip ID：S3 为 9，C6 为 13。

## 8 怎么玩（给玩家）

| 时机 | 操作 |
|---|---|
| 开始 | 两块板都进入 GAMES → CO-OP，自动搜索并配对，出现 “CHAPTER 1 / THE SPLIT” 倒计时 |
| 序章 | 两人都按住 A：我的键点亮对方的灯，两盏灯都亮了才能往前走 |
| 第 1 段 | 底部写着 “HOLD A FOR X” 时，按住 A 给对方搭桥；对方走过去之后可以松开 |
| 第 2 段 | 按住 A 会给对方搭桥，但也会在对方面前升起墙；对方喊 “LET GO” 时要松开 |
| 掉下去 | 1.5 s 后回到最近的旗子 |
| 暂停 / 离开 | 短按 B 暂停（两人都按 A 或 B 才继续）；长按 B 1 s 离开 |
