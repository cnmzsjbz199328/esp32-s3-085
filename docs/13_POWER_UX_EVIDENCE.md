# 开机、唤醒与关机体验：实施、测试与烧录证据

2026-12-13 至 2026-12-16（Australia/Adelaide，ACDT = UTC+10:30；日志时间为 UTC）。执行提示见 [11](11_POWER_UX_INDEPENDENT_AGENT_PROMPT.md)，审核与根因见 [12](12_POWER_UX_AUDIT_AND_PLAN.md)。证据目录：`logs/power_ux_20261213/`（下文省略此前缀）。实现者不自签阶段；失败与中止的原始输出都保留。

## 0. 结论

- **S3**：PWR 改为非阻塞状态机，开机或唤醒的那次按压不会关机，必须先松开；亮屏时按住 2 s 才关机；USB 供电时松手后自动重新锁存并说明原因。首屏提前约 210 ms。USB 下的三种按法和熄屏时长按已由用户目视确认。电池下（12-15 18:0x ACDT，用户操作 1 次）：亮屏长按 2 s 后真正断电；断电后轻点 PWR 不开机；按住稍久开机，松手后保持开机（`reset=1`、`PWR held at boot=1`，4.6 h 后仍开着）。启动画面目视仍未做。
- **USB 常亮**（用户决定，12-15 至 12-16，两板都改）：接着电脑（有 USB SOF 帧）时，亮着的屏幕不再自动熄，C6 也不浅睡；帧消失（拔线或电脑睡着）时从这一刻重新计时；帧恢复时**不主动点亮黑屏**，按一下键即可。第一版会在帧恢复时亮屏，实测 Mac 睡着时每约 15 min 的后台唤醒都会点亮屏幕、再亮 10 min，整夜大部分时间亮着，用户因此选了现在的规则（§1 S3-7、C6-8）。
- **C6**：接着电脑时不再进入浅睡（串口、刷机、Wi-Fi 保持可用）。唤醒时先亮屏再恢复 Wi-Fi。验收中发现并修复了一个更严重的问题 **C6-6：浅睡唤醒后背光亮、画面黑，直到断电重启**（用户看到的就是“死机”）。修复已刷入，读回值和用户目视都已确认。
- **C6 开发通道**（用户离开后自主完成）：查明并修复 **C6-7：浅睡后 USB 串口偶发只收不发、只能复位**（Mac 在睡眠中复位端口，HWCDC 那一包丢了 WR_DONE；固件现在自动补发，见 §1）。另记录一次新发现、原因未确定的 IDF 断言（`spi_flash_munmap`，发生在 OpenOCD 读内存期间），并去掉了它所在的逐帧 otadata 映射。
- C6 自然浅睡后的 PLUS、BOOT 唤醒各由用户目视 1 次：“马上亮，画面正常”（C6-6 修复的补充目视）。
- 板上版本：S3 app `334ede56…`（源 f562bbe）；C6 app `652003e5…`（源 0b7a409）。两板都在 2026-12-16 00:19–00:20 ACDT 写入，回读一致。co-op 共享核心、协议、配置都没改（27 个复用文件一致，cfg v3/9ed99135）。
- 用户离开期间，这台 Mac 反复进入维护睡眠（`pmset -g log`）。此前记为“串口停滞约 8 分钟后自行恢复”的现象，以及本轮一次 655 s 的 esptool 写入和一次 15.5 min 的停顿，起止时间都与 Mac 睡眠分秒吻合，**是主机睡眠，不是板子的问题**。

## 1. 逐板：症状、根因、硬件边界、修复、前后对比、证据等级

### S3（Star Relay S3，ESP32-S3-LCD-0.85）

| 编号 | 用户症状 | 根因 | 修复（提交） | 前 → 后 | 证据 |
|---|---|---|---|---|---|
| S3-1 | 电池下按住 PWR 开机，画面出来约 2 s 后又显示 BYE 关机 | 开机那次按压被当作新的长按开始计时 | `hal/pwr_key_s3.h` 状态 BootHold：开机时已按下的 PWR 一直消费到真正松开（30 ms 去抖）（f01e7f8） | 开机持有会关机 → 开机持有永不关机 | 主机测试 E1（83 项）；设备注入 E2（`:pwr`）；电池实测 1 次（`human-r8`）：按住 PWR 开机，`reset=1`、`PWR held at boot=1`，松手后保持开机，4.6 h 后仍开着、无关机记录；画面出现后又按了多久没有记录 |
| S3-2 | 熄屏后按电源键仍黑屏，长按反而关机 | 熄屏唤醒只看 KEY/BOOT；PWR 只有关机逻辑 | 熄屏时 PWR 按下立即亮屏，并消费到松开（WakeHold） | 熄屏按 PWR：关机 → 只亮屏 | E2，用户目视：2026-12-14 15:35:08 ACDT 黑屏按住约 4.9 s，只亮屏，无关机（`hands-on-r4`：`awake (screen only)` → `consumed press ended`） |
| S3-3 | 关机或 USB 判断时“卡住” | `delay(1500)` 与 `while(PWR)` 阻塞 loop | 非阻塞；关机步骤在 loop 中执行，不打断 NVS 写入 | 按住期间串口、按键全停 → 按住期间 `:power-status` 0.407 s 回复 | E2（`s3-power-r2b`） |
| S3-4 | 开机灯和屏幕不尊重设置 | 先点灯、开背光，后读 NVS | 先读设置，再点灯和亮屏 | — | E2（r2b 检查项）；灯的观感待用户 |
| S3-5 | 不知道真实启动耗时 | 计时从 `Serial.begin` 开始 | 按 RTC 记录锁存、首灯、首屏、就绪；GC9107 复位等待缩短，背光在首帧之后才开（5e2d27a） | 锁存后首屏 +501 ms、主页 +551 ms → **首屏 +292 ms、主页 +341 ms**；首灯 +3 ms | E2（`s3-power-first` 对比 `s3-power-r2b`，均为 USB 复位后） |
| S3-6 | 开机时不知何时可以松手 | 无提示 | 启动画面 “STARTING”，仍按着时显示 “RELEASE PWR”；就绪后仍按着则首页横幅提示 | — | E1；**画面目视未做**（12-15 电池开机时用户“没留意画面”） |
| S3-7（用户需求） | 接着电脑调试时屏幕 600 s 后自动熄灭，不方便 | 熄屏计时不看 USB | USB 主机在（3 s 内有 SOF）时每帧刷新活动时间：亮屏不自动熄；主机消失即从此刻重新计时；主机回来不点亮黑屏；菜单 SCREEN OFF 仍有效（94f24e5，回来不亮屏 f562bbe）。`:power-status` 增加 `usb_keep_lit` | 接电脑 600 s 熄屏 → 一直亮 | E2：真实空闲 12.7 min 一直亮（`usblit-r9/real-idle`，`idle_ms` 一直 5–16 ms）；设备测试 35/35（含菜单熄屏保持、KEY 再亮）；用户 1 次（12-16 00:22 ACDT）：熄屏时拔 USB，约 10 s 后插回保持黑屏，按 KEY 亮起，“符合预期”。只看得到电脑：只接充电器时按普通 600 s 熄屏 |

电池实测（`human-r8`，12-15 约 18:05–18:11 ACDT 操作，22:47 读数，用户 1 次）：
- 关机：拔 USB，KEY 亮屏，亮屏按住 PWR 到 “POWER OFF / RELEASE PWR” 后松手，屏幕和灯全灭，“断电了”；等 5 s 尽量短地轻点 PWR，**不开机**。
- 开机：“不是短按，多按一会儿就开机了”。读数 `reset=1 rtc_since_power_valid=1 latch=12 ms`；锁存后首灯 +3 ms、首屏 +292 ms、主页 +341 ms，与 USB 复位相同。
- 12 ms 只是芯片上电复位（RTC 开始计数）到 `setup()` 第一句的时间。轻点不开机，说明按键到上电复位之间还有一段时间（电源爬升、EN 延时），固件测不到。RTC 本身可信：22:56 的 USB 复位读到 `latch=17120920 ms`，倒推上电约为 18:11，与这次开机吻合。“上电复位到 setup 只要 12 ms”是否偏短：**未确定**。

硬件边界：PWR（GPIO5）既可读，也是硬件开机键；软件断电只能拉低 GPIO2 锁存，**插着 USB 时无法断电**。电池下按住 PWR 时由按键本身供电，松开才真正断电。BOOT 是绑带脚，开机时按住会进入下载模式（黑屏）。S3 固件不进入浅睡。

USB 下的用户目视（E2，2026-12-14 15:29:51–15:30:12 ACDT，`hands-on-r4`，用户回答“三次都和预期一致”）：
- 短按显示 “HOLD PWR 2s = OFF”；
- 按住约 1 s 后松开，显示进度条和 “RELEASE = CANCEL”，随后 “POWER OFF CANCELLED”；
- 按住约 3 s：到 2 s 时显示 “POWER OFF / RELEASE PWR”，松开 0.8 s 后显示 “STILL ON / USB POWER”。日志：`power-off requested 1095 ms ago`，即满 2 s 后约 0.3 s 松手。

### C6（DeskOS）

供电：12-15 23:00 ACDT 拔掉 C6 的 USB 约 2 s 再插回，C6 没有复位（`reset` 仍为 11，计数保留），说明这块板当时接着电池。下文 12-15 之前写的“USB 供电、无电池”应理解为“当时按无电池处理”，是否一直接着电池：**未确定**。

| 编号 | 用户症状 | 根因 | 修复（提交） | 前 → 后 | 证据 |
|---|---|---|---|---|---|
| C6-1/2 | 接着电脑时 USB 已枚举，但串口、网络无响应，esptool 连不上 | 空闲 40 min 后浅睡，策略不看 USB 主机 | 有 USB 主机（3 s 内有 SOF）时只熄屏，不浅睡（9319345） | 真实空闲 30 min：入睡 → `light sleep held off: USB host attached`（2026-12-14 10:27 ACDT 与 16:45 ACDT 各 1 次）；熄屏时 esptool 可连接 | E2 |
| C6-3 | 唤醒后很晚才亮屏 | 先启动 Wi-Fi 再亮屏 | 先闪灯、亮屏，再恢复 Wi-Fi；记录点亮用时（9319345） | 唤醒到亮屏 **122–123 ms**（软件计时；18 次睡眠的读回值，含 1 次 PLUS 唤醒）；Wi-Fi 在唤醒后 **3.04–3.10 s** 恢复（3 次，网页轮询，分辨率不超过 0.7 s） | E2 |
| C6-4 | 偶发“要按三次” | 极短唤醒按压不产生边沿，下一次真按被吞 | 唤醒后 150 ms 内无边沿且无键按住即清除 | — | E0/E1；设备上未构造极短按压 |
| C6-5 | 按 PWR 期望开机或唤醒 | PWR 只接 U2 ECJ23001，固件看不到 | 无固件改动；操作表写明 | 插着 USB 短按 PWR（<0.5 s）：无反应、无复位（2026-12-15 09:42–09:48 ACDT，1 次） | E2（只有这一种按法）；长按、电池下：未确定 |
| **C6-6**（新） | 电脑睡一夜后或强制睡眠后按 PLUS：灯有反应、背光亮，**屏幕一直黑**；再息屏、唤醒也不恢复；用户以为死机按了 PWR，日志出现 `reset=1` | SDK 打开 `CONFIG_ESP_SLEEP_GPIO_RESET_WORKAROUND=y`（自编译 SDK 与 Arduino 自带配置都是），浅睡时把焊盘隔离成悬空。LCD 复位（GPIO4）、片选（GPIO5）等输出因此悬空，面板被复位或收到噪声，唤醒只发 SLPOUT，不重新初始化 | 每次浅睡前，对 LCD RST/CS/DC/SCLK/MOSI、背光、SD 片选、LED 数据共 8 个脚清除 `SLP_SEL`，保持正常驱动；PLUS/BOOT 唤醒脚不动（82c8915）。`:power-status` 增加 `sleep_isolated` 读回 | 首次睡眠前 `sleep_isolated=0xbf`（7 个输出会被隔离，含 RST/CS）→ 每次睡眠后 `0x00`。修复前，用户 3 次目视都是黑画面；修复后，2026-12-15 09:53 ACDT 强制睡眠 2 s 后用户看到“正常显示桌面”；自然浅睡后用户目视 2 次（`human-r8`）：14:59 起睡约 3 h，18:04 按 PLUS；18:53 起睡约 4 h，22:54 按 BOOT。两次都是“马上亮，画面正常”，`cause=7`、亮屏 122 ms、`sleep_isolated=0x00` | E2：寄存器读回（c6-power-r3/r4、keep 试验 5 次、浸泡 8 次）+ 用户目视（修复后 3 次：定时、PLUS、BOOT 各 1）。面板是被复位还是收到乱码：**未确定**。旧固件是否同样有此问题：很可能（同一 SDK 与引脚），**未确定** |
| **C6-7**（新，开发通道） | 接着电脑做强制浅睡后，串口偶发“能收命令、不再输出”，只能复位（修复前：端口开着的强制睡眠 35 次中 6 次，约每 6 次 1 次） | C6 没有 USJ 浅睡支持，IDF 浅睡时关掉 USB Serial/JTAG 的时钟和焊盘。Mac 看到设备不应答，有时在睡眠中复位端口、重新枚举。之后 HWCDC 已提交的那一包丢了 WR_DONE：`EP1_CONF.data_free=0`，IN 端点 1 却是空的（state 1）；主机一直轮询，设备一直 NAK；HWCDC 没收到总线复位中断，不会重新提交 | `ui::loop` 每 100 ms 检查一次：上述状态持续 300 ms 且有主机 SOF 时，写一次 WR_DONE（最多每秒一次），并在 `:power-status` 里计 `usj_kicks`。只是没人读的待发包处于 state 2，不受影响（d50b28f） | 修复前：端口开着的强制睡眠中，出现“端口消失→重新枚举”的 5 次全部失效（probe-r1 2 次、r3 1 次，另有浸泡 2 次），只能复位。修复后（f80676ed）：58 次强制睡眠中出现 7 次端口复位（r6 trials16 第 8 次、trials10b 第 7 次；r7 trials16b 第 1、6、8、10、13 次），每次 `usj_kicks` 恰好加 1，串口自行恢复，没有失效；其余 51 次计数不增加 | E2：OpenOCD 现场读寄存器 + 手动写 WR_DONE 不复位即恢复（r3 E1/E2）；新固件 58 次试验。端口复位后：修复前 6/6 失效 → 修复后 0/7 |
| **C6-8**（用户需求） | 接着电脑调试时屏幕 600 s 后熄灭；Mac 只睡 65 s，C6 就进入浅睡（12-15 14:58），醒来后串口、Wi-Fi 都没了，直到按 PLUS | 熄屏计时不看 USB。C6-1/2 只拦了浅睡。主机消失 3 s 后，空闲已超过 40 min 的板子立刻浅睡 | USB 主机在、屏幕亮着时，每帧刷新最后操作时间：亮屏不自动熄、不浅睡；主机消失即从此刻重新计时；主机回来不点亮黑屏（c5c3eb8，回来不亮屏 0b7a409）。加速空闲测试在下一次按键前不受此规则影响。`:power-status` 增加 `usb_keep_lit` | 接电脑 600 s 熄屏 → 一直亮；Mac 打盹 → 10 min 后才熄屏、40 min 后才浅睡 | E2：真实空闲 12.7 min 一直 `stage=0`（`usblit-r9/real-idle`）；`power_usb_test` 20/20（两版各一次）。第一版（帧恢复即亮屏）在 Mac 睡眠期间的缓冲日志里：两次“主机消失 → 约 10 条 60 s 内存日志后熄屏”，两次“主机回来 → 亮屏”（`usblit-r9/unplug-after.txt`）。“拔线 10 min 熄屏 → 插回保持黑 → PLUS 亮”：用户不想等 10 min，**未做** |
| **C6-9**（新，主机侧） | 强制睡眠测试后 C6 的串口设备消失，重插才回来；板子本身在运行（网页正常） | C6 睡着时 USB 不应答。打开端口会使 macOS 复位端口，再给设备分配地址，约 8 s 内失败 8 次后判定 “persistent enumeration failures”，禁用该口，直到物理重插（12-15 22:57:48–55） | 固件无法修复（睡眠中 USB 硬件被关）。C6-8 让接电脑时不再睡；测试脚本把“睡眠中跑 esptool”改为可选 `--esptool-in-sleep`，端口不回来时如实记录，不再崩溃（4800b19） | 以前的强制睡眠多短于 8 s，所以总能重新枚举（12:39/12:40 各 2 次失败后恢复） | E2：主机内核日志 1 次（`usblit-r9/kernel-port-disabled.txt`、`usblit-r9/c6-power`）。自然浅睡中 Mac 醒来是否也会这样：两次自然浅睡后串口都正常，**未见**，频率**未确定** |

C6-6 的发现过程（原始日志都保留）：
- `hands-on-r4`：14 日 15:32 ACDT 做强制 60 s 睡眠，定时器唤醒后串口没有输出。15:34:50 用户按键后出现 `reset=1`；同日 15:29:24 也有一次 `reset=1`，用户说那次“可能按到了 PWR”。
- `hands-on-r4/r5`：强制 2 s 睡眠后，`sleeps=1 cause=4 last_wake_lit_ms=123`，软件认为背光 80%；用户看到“灯变换了亮的位置，屏幕是黑的”。桌面选中项随按键切换，说明 CPU 在运行。
- `hands-on-r6/r7`：15 日早晨电脑睡过一夜，C6 自然浅睡（`sleeps=2 cause=7`）。用户按 PLUS 后：“LED 灯亮，背光似乎亮了，但屏幕是黑的”。网页 `/api/info` 可以应答。实验 1：再走一次普通的“息屏 → 唤醒”，仍然是黑画面。
- 12-09 浅睡功能上线时（C6 `Desk/docs/06_EVIDENCE.md`），“唤醒恢复”用的是画布截图，看不到面板实际显示，所以当时没有发现。C6 06 第 120 行记录的“09:36–10:25 无响应，按键后 power-on 复位，原因未定”与本问题表现一致，**是否同源未确定**。

USB 串口在浅睡前后的行为（开发与测试通道，**不是玩家路径**；有 USB 主机时产品策略不睡）：
- 主机在睡眠期间一直开着端口时，唤醒后第一次请求收不到回复，重开端口即恢复（keep 试验 5/5，浸泡 8/10）。
- 偶发：入睡瞬间端口断开，唤醒后重新枚举，但串口只收不发，只能复位恢复。这就是 **C6-7**，原因已查明（E2），d50b28f 起由固件自动恢复。查明过程见下。
- 一次 power 测试结束后，串口停滞约 8 分钟后自行恢复（`c6-flush-r5/soak10/serial.log` 开头，23:56:27→00:04:44 UTC）。**原因已查明：Mac 维护睡眠**（`pmset -g log`：10:26:26 ACDT 入睡，10:34:45 暗唤醒）。
- esptool 刷机走 USJ 硬件复位，不受影响；本轮所有写入都成功。f80676ed 那次写入用了 655 s（平常约 30 s），中途在 70% 停了约 10 min，同样是 Mac 睡眠（11:20:23–11:31:13 ACDT），esptool 自身校验通过，独立回读一致。

C6-7 的查明过程（`c6-usb-loss-probe-r1/r2/r3`，`c6-mmap-assert-forensics`）：
- 统计：修复前，端口开着的强制睡眠中，出现“入睡即断开→唤醒后重新枚举”的 **6 次全部失效**（浸泡第 3、7 轮，probe-r1 第 8、10 次，r3 第 4 次，hands-on-r8 1 次）；没有端口事件的 29 次全部正常（需重开端口）。keep=0x00 的 6 次（probe-r1）没有端口事件，样本太少，不能说明与 C6-6 修复有关或无关。
- 主机内核日志（`log show`）：入睡瞬间 IN 端点和控制端点“pipe stalled”。失效的那几次，macOS 还复位了端口，在 C6 睡眠中两次 setAddress 失败，于是销毁设备；唤醒后约 0.15 s 重新枚举成功。之后每次关闭端口，都有 16 个 IN 请求从未完成就被中止。
- OpenOCD 通过 C6 自带的 USB-JTAG 只读寄存器，不停 CPU、不复位：失效时固件仍在运行（tick 在走，网页 200），命令字节到达了 `rx_queue` 并被读走，回复进入发送环形缓冲后不断积压。`EP1_CONF=0`（发送 FIFO 不空闲），`IN_EP1_ST=1`（USB 侧缓冲为空），`INT_ENA` 仍开着 IN_EMPTY，`connected=1`。
- r3 现场实验：E1 清掉 IN token 标志，端口关着时不再置位，端口开着 1 s 就重新置位，说明主机在轮询、设备在 NAK。E2 对 `EP1_CONF` 写一次 WR_DONE，主机立即收到积压的 15 字节；随后两次 `:power-status` 都正常回复，同一次开机（`reset=12`），没有复位。
- 修复后（f80676ed，`c6-usjkick-r6`）：见 §1 C6-7 一行和 §3。

新发现（原因未确定）：`c6-usb-loss-probe-r2` 第 1 次唤醒后约 5 s，C6 触发 IDF 断言 `spi_flash_munmap … invalid handle, or handle already unmapped`（开机 289 s；`esp_mmu_unmap: munmap target pointer isn't mapped yet`）。当时 OpenOCD 正在只读探测，所以 panic 停在了调试器里，没有自动重启。
- 取证：随后接 GDB 时，OpenOCD 自动做了 JTAG CPU 复位（“Memory protection is enabled”），panic 寄存器丢失，但 RAM 保留。
- 从 RAM 中得到：当前任务是 loopTask；扫栈还原出调用链 `loop()`（DeskOS.ino:660）→ `sys::otaConfirmIfPending()` → `esp_ota_get_state_partition` → `read_otadata` → `spi_flash_munmap`。
- 矛盾之处：loopTask 栈上的映射句柄是 `list_num=1`、`vaddr=0x421d0000`，而 MMU 驱动的块链表里，此时正好有一块 `vaddr 0x421d0000`、物理 0x0–0x10000 的映射。按 IDF 源码，这种情况不应报“找不到”。
- 时间上，崩溃落在 OpenOCD 探针运行期间（由 tick 推算；强制睡眠期间 FreeRTOS tick 不走，约 6 s 为推算值）。此前 15 次探针都没有出问题。
- 是 OpenOCD 引起，还是固件或 IDF 的竞争：**未确定**。
- 处理：找到 `otaConfirmIfPending()` 在健康点之后每一帧都映射、解除映射 otadata 页（每次都会停一次 cache）。10c5316 改为每次开机只读一次（状态只会因这次调用或新的 OTA 改变，而 OTA 会重启）。之后不再对运行中的 C6 做 OpenOCD 探针。
- 睡前那行 `[POWER] light sleep` 常常缺少结尾换行（c6-power-r3 因此 18/19）。改为睡前 flush（17063ed）后，r4 19/19，浸泡 10/10 行完整。

## 2. 玩家操作表（数字均为本轮实测；“未测”的不推导）

| 板 / 场景 | 按哪个键、多久 | 松手前看到什么 | 最晚何时就绪 | 如何恢复 |
|---|---|---|---|---|
| S3 开机（电池） | 按住 PWR，直到屏幕亮；轻点不会开机（用户 1 次） | “STAR RELAY / STARTING”，仍按着时显示 “RELEASE PWR”（画面目视**未做**）；看到画面即可松手（画面只在锁存后才出现） | 上电复位后 12 ms 锁存，再过 0.29 s 首屏、0.34 s 主页（电池冷启动 1 次）；按下 PWR 到上电复位的时间固件测不到 | 松手后黑屏 = 没开机：再按住到看到画面 |
| S3 关机（电池） | 亮屏时按住 PWR 2 s（0.3 s 出现进度条，实测 2.01–2.06 s 满） | “POWER OFF / RELEASE PWR”，灯灭；满之前松手 = “POWER OFF CANCELLED” | 松手即断电（用户 1 次：屏和灯全灭） | 按住 PWR 开机 |
| S3 关机（插着 USB） | 同上 | 同上；松手 0.8 s 后（实测 0.85 s）显示 “STILL ON / USB POWER”，3.5 s 后回原页面 | 一直开着 | 要真正关机：先拔 USB，再亮屏长按 2 s |
| S3 熄屏 / 唤醒 | 电池或充电器：600 s 无操作自动熄屏（设置可改）。接着电脑：亮屏不自动熄（真实 12.7 min）；拔线或电脑睡着后从那一刻再计 600 s；菜单 SCREEN OFF 随时熄屏。唤醒：KEY / BOOT / PWR 任意一键；插回电脑不会点亮黑屏（用户 1 次） | 第一下只亮屏；用 PWR 唤醒时一直按着也不会关机（用户实测约 4.9 s），松手后才算下一次 | 立即 | — |
| S3 睡眠 | 无（S3 不睡眠，熄屏后 CPU、USB、联机都在） | — | — | — |
| C6 开机 | 插 USB（这块板接着电池时，插拔 USB 不复位）；PWR 是硬件键，时序**未确定** | “C6 DESK / STARTING…” | 上电后 setup 28 ms；首灯 +3 ms、首屏 +362 ms、启动器 **+592–600 ms**（约上电后 0.63 s） | — |
| C6 关机 | 固件不能关机；无电池时拔 USB，有电池时**未确定** | — | — | 插着 USB 短按 PWR 无反应（1 次）；长按**未确定** |
| C6 熄屏 / 唤醒 | 电池或充电器：600 s 无操作熄屏。接着电脑：亮屏不自动熄（真实 12.7 min）；拔线或电脑睡着后从那一刻再计 600 s。唤醒：PLUS 或 BOOT 按一下；电脑回来不会点亮黑屏 | 第一下只亮屏，不操作界面 | 约 0.13 s（面板 SLPOUT 120 ms；串口注入实测 130 ms） | — |
| C6 浅睡（仅无电脑：电池、充电器、电脑睡着） | 熄屏后再 1800 s 自动入睡；PLUS 或 BOOT 按一下唤醒 | 先闪灯，画面在唤醒后 0.12 s 点亮（此前 18 次读回，本轮又 4 次：自然 2、定时 2，都是 122 ms），原界面保留；自然浅睡后 PLUS、BOOT 各 1 次用户目视“马上亮，画面正常” | Wi-Fi 唤醒后约 3.1 s 恢复（3 次） | 修复前的固件唤醒后可能“背光亮、画面黑”：拔插 USB 重启 |
| C6 接电脑（USB 主机在） | — | 亮屏保持亮（真实 12.7 min）；永不浅睡；串口、刷机、Wi-Fi 一直可用 | — | 电脑睡着时：10 min 后熄屏，再过 30 min 浅睡；电脑醒来不会点亮或唤醒 C6，按 PLUS / BOOT。浅睡中若 macOS 放弃了这个口（C6-9），串口要重插 USB 才回来，板子本身正常。开发时串口无回应，先重开端口（主机旧句柄停住，每次都需要）；端口在睡眠中被主机复位过的情况，f80676ed 起固件会自行补发，不再需要复位（实测 7 次，全部自行恢复） |

## 3. 影响的代码路径与测试

**S3**（本仓库）：`firmware/StarRelayS3/src/hal/pwr_key_s3.h`（纯逻辑状态机）、`src/sys/power_s3.{h,cpp}`、`src/sys/platform_s3.h`（PowerView）、`src/ui/ui_s3.cpp`（关机画面与横幅，`:power-test`，USB 常亮 `usbHostAttached`/`usb_keep_lit`）、`src/hal/display_s3.cpp`（GC9107 复位与首帧后开背光）、`StarRelayS3.ino`（启动时间线、`:power-status`、`:pwr`）。工具：`tools/pwr_key_test.cpp`、`tools/host_tests.sh`、`tools/power_s3_device.py`、`tools/preflash_check.py`、`tools/serial_capture.py`（本轮改写：逐行 FIFO 命令、时间线、端口丢失自动重开、`reopen` 命令、跨端口变化的半行单独标注）。

**C6**（`../esp32-c6`，分支 feat/miniapp-platform）：`Desk/DeskOS/src/ui/ui.cpp`（USB 主机判断、USB 常亮 `usb_keep_lit` 与 `s_usb_idle_test`、唤醒顺序、浅睡前保持输出、`sleep_isolated`、睡前 flush、`usjTxWatch` 与 `usj_kicks`）、`src/ui/ui_power.h`、`src/sys/ota.cpp`（`otaConfirmIfPending` 每次开机只读一次）、`DeskOS.ino`（`:power-test …|keep`、启动时间线）。测试：`Desk/test/power_usb_test.py`（新增 USB 常亮检查与 `--esptool-in-sleep`）、`power_sleep_usb_trials.py`（新增 `--probe-tcl/--probe-url/--stop-on-silent`）、`power_wifi_resume.py`。OpenOCD 探针脚本只适用于 01ebf12e：`c6-usj-probe-01ebf12e.tcl`。

| 运行 | 结果 | 说明 |
|---|---|---|
| 主机测试 `host-first.txt` | exit 0；pwr_key_s3 83/0；C6 全套通过；golden 15 ok | E1 |
| S3 构建 | Chip ID 9；app 1111056 B | — |
| C6 构建 `c6-pins-r3`、`c6-keep-r4`、`c6-flush-r5` | 均 exit 0，Chip ID 13，镜像有效 | — |
| `s3-power-first` | **29/32 失败**（启动时序） | 推动了 5e2d27a |
| `s3-power-r2` | **27/32 失败**（测试脚本把 `[BOOT]` 行的 `latch=` 当成状态） | 只修了脚本 |
| `s3-power-r2b` | 32/32 | 状态回复 0.407 s，满 2 s 用 2.063 s，USB 判定 0.85 s |
| C6 preflash 2026-12-13 11:47 | **失败**：No serial data（旧固件在浅睡）；用户按 PLUS 后继续，未重复复位 | — |
| `c6-power-first` | **12/17 失败**（用户此前启动了计时器，阻止入睡） | — |
| `c6-power-r2` | 16/17（Wi-Fi 那行在端口关闭时打印，丢失） | 后改为主动 `:net` 查询 |
| `radio-power-first` | **中止**（脚本 KeyError） | 原样保留 |
| `radio-power-r2` | 17/17 | S3 关机只停 co-op 一次，C6 离开会话；S3 在 USB 下重新锁存 |
| `c6-power-r3`（82c8915） | **18/19 失败**：睡前那行被截断 | 机理项：0xbf；修复项：0x00 |
| `c6-keep-r4/trials`（ffc6481） | 5/5 唤醒，串口需重开；掩码读回 0x00/0xff/0x00/0xff/0xfc | 端口在睡眠中未断 |
| `c6-power-r4`（17063ed） | 19/19 | 睡眠入口行完整 |
| `c6-flush-r5/soak10` | 10/10 按时唤醒，每次 0x00、122 ms；**第 3、7 轮串口失效**，各复位 1 次 | 见 §1 USB 串口 |
| `c6-flush-r5/wifi-resume` | 3.10 / 3.05 / 3.04 s | — |
| 现场记录 `hands-on-first`…`r8` | r2：90 min 内用户未操作，C6 无输出（电脑睡眠）；r3：无按键操作，但记到 C6 真实空闲入睡被拦下；r4–r8：见 §1 | `c6-morning-probe/NOTE.md`：一夜状态无法确定；误向 C6 发送了 `:info`（C6 没有此命令） |
| `final-status` | S3：fw 0.2.0、cfg v3/9ed99135、锁存 1；C6：`sleeps=5`、`sleep_isolated=0x00`、Wi-Fi 已连接 | 2026-12-15 10:41 ACDT（01ebf12e；之后被 f80676ed 取代） |
| `c6-usb-loss-probe-r1`（01ebf12e，0xff/0x00 交替 12 次，每次 OpenOCD + 网页探针） | 10/12 正常；**第 8、10 次失效**（都为 0xff，都在入睡时端口断开），各复位 1 次 | 失效时固件仍在运行，命令已收到，回复积压在发送缓冲 |
| `c6-usb-loss-probe-r2`（0xff，`--stop-on-silent`） | 2 次正常后**中止**：第 1 次唤醒后的探针期间 C6 触发 `spi_flash_munmap` 断言，停在调试器里 | 取证在 `c6-mmap-assert-forensics/`；用 OpenOCD `reset run` 恢复（`reset=12`） |
| `c6-usb-loss-probe-r3`（0xff，只做网页探针，`--stop-on-silent`） | 4 次正常，**第 4 次失效**并保留现场；`usj-experiment-e1/e2/e2b.log`：WR_DONE 一次写入后不复位即恢复 | C6-7 的直接证据 |
| `c6-usjkick-r6`：构建、preflash、写入、回读 | 构建 exit 0、Chip ID 13、无新警告；preflash all_ok（备份 4917a1c9…）；写入 655 s（Mac 睡眠）、校验通过；回读 f80676ed 一致 | — |
| `c6-usjkick-r6/host-tests.txt` | exit 0；27 个复用文件一致，C6 主机测试全过，coop_peer selftest 0 失败 | E1 |
| `c6-usjkick-r6/trials16`（f80676ed） | **16/16 正常**；第 8 次端口复位 → `usj_kicks=1`，串口自行恢复 | — |
| `c6-usjkick-r6/power-r6`（`power_usb_test.py`） | **19/19**；首屏 +362 ms、启动器 +593 ms；唤醒 122 ms 亮屏；`sleep_isolated` 0xbf→0x00；smoke 11/11 | 回归 |
| `c6-usjkick-r6/trials10b` | **10/10 正常**；第 7 次端口复位 → `usj_kicks=1`。第 1 次前有一段 15.5 min 空白，与 Mac 睡眠（12:03:06–12:18:37 ACDT）吻合 | — |
| `c6-usjkick-r7/trials16a`、`trials16b`（`caffeinate -i -s`，Mac 不睡） | **16/16、16/16 正常**；16a 无端口复位，计数保持 1；16b 端口复位 5 次，计数 1→6，每次恰好加 1 | 无误触发 |
| `human-r8`（用户在场，12-15 18:01–22:54 ACDT） | C6 自然浅睡后 PLUS、BOOT 各 1 次正常；S3 电池关机、轻点、开机各 1 次（见 §1）；`c6-kernel-usb.txt`、`mac-pmset-*.txt`、`c6-second-sleep.txt`：Mac 睡眠导致 C6 两次自然浅睡 | 读数时间与操作时间相隔数小时（用户离开），开机记录仍完整 |
| `usblit-r9`：构建、主机测试、preflash、写入、回读（S3 94f24e5 → a45cb178…；C6 c5c3eb8 → fddf7ddc…） | 构建 exit 0，无新警告；主机测试全过；两板 preflash all_ok（备份 665f1f97… / 4e688e44…）；写入校验通过；回读一致 | 12-15 22:55 / 22:56 ACDT 写入 |
| `usblit-r9/s3-power` | **35/35**（新增 3 项：接电脑空闲计时不走、菜单熄屏保持、KEY 再亮） | — |
| `usblit-r9/c6-power` | **中止**：14 项通过后，“睡眠中跑 esptool”一项失败（端口不存在），随后脚本因端口消失崩溃 | C6-9；用户重插后恢复，板子未复位 |
| `usblit-r9/c6-power-b`（改脚本后） | **20/20** | — |
| `usblit-r9/real-idle`（两板接电脑不操作 23:04–23:16:51，每 60 s 查询） | 两板始终亮屏：S3 `off=0`、`idle_ms` 5–16 ms；C6 `stage=0` | 超过 600 s 熄屏时间 |
| `usblit-r9` 拔插测试 | **无效**：`caffeinate` 23:16:51 结束，Mac 23:17:48 自动睡眠，用户操作时板子本来就看不到电脑。C6 缓冲日志意外记录了 Mac 后台唤醒反复点亮屏幕（见 C6-8），促成 0b7a409 / f562bbe | `unplug-timeline.txt`、`unplug-after.txt` |
| `usblit-r10`：构建、主机测试、preflash、写入、回读（S3 f562bbe → 334ede56…；C6 0b7a409 → 652003e5…） | 构建 exit 0，无警告；主机测试全过；两板 preflash all_ok（备份 4e87a39f… / 9a2a01fa…）；写入校验通过；回读一致 | 12-16 00:19 / 00:20 ACDT 写入 |
| `usblit-r10/s3-power`、`c6-power` | **35/35**、**20/20** | — |
| `usblit-r10` 拔插（`caffeinate` 开着） | S3：用户“符合预期”（熄屏时拔线、插回保持黑、按 KEY 亮）；C6 部分用户不想等 10 min，**未做**。C6 之后一直拔着线（电池供电） | — |

## 4. 提交、哈希、烧录与回滚

| | S3 | C6 |
|---|---|---|
| 源提交（本地，未推送） | 36dd8a4 docs、f01e7f8 状态机、5e2d27a 启动；USB 常亮 94f24e5、9ff7717（测试）、f562bbe（回来不亮屏）；本文与工具另行提交 | 9319345、33b2bd1、82c8915、ffc6481、17063ed、73e6f4f（试验脚本）、83f11af（测试）、6b741f9（Wi-Fi 测量）、81b81b0（06/24 文档）；用户离开后：d50b28f（C6-7 自动补发）、10c5316（otadata 只读一次）、66bd5ba（试验脚本探针）；用户在场：c5c3eb8（USB 常亮）、7e7e258（测试）、0b7a409（回来不亮屏）、4800b19（测试：睡眠中 esptool 改为可选） |
| **板上 app**（SHA-256） | `334ede5601cf3864af82f8c7307754a1e07a6d981ae422215bd3b11dd4735aa0`，1111248 B，源 f562bbe。2026-12-16 00:19 ACDT 写入 app0（0x10000），esptool 校验通过，**独立回读一致**（`usblit-r10/s3-readback.txt`） | `652003e5786fab398a6db58caf01f2df897ccea7f26a423874d269200234aaca`，1954896 B，源 0b7a409（含 d50b28f、10c5316）。2026-12-16 00:20 ACDT 写入 app0，esptool 校验通过，**独立回读一致**（`usblit-r10/c6-readback.txt`） |
| 本轮镜像链 | 1f1b9934…（轮前）→ 70be59b1…（power-r1，已写入）→ d532b86d…（5e2d27a）→ a45cb178…（94f24e5，12-15 22:55）→ 334ede56…（f562bbe） | 35cfc2a2…（轮前）→ c5dc586c…（33b2bd1，含 416b05c 离线提示补丁）→ e98875e4…（82c8915）→ dcb8e9df…（ffc6481）→ 01ebf12e…（17063ed）→ f80676ed…（10c5316）→ fddf7ddc…（c5c3eb8，12-15 22:56）→ 652003e5…（0b7a409）。power-r1 `cd17bc0d…` **从未写入** |
| 写入前检查 | chip-id 9；整片备份；分区表一致；启动槽 app0；app0 内为预期旧镜像 | chip-id 13；同左，每次写入前都做（`*/preflash-result.txt` 中 all_ok true） |
| 配置 / 共享核心 | cfg v3/9ed99135，协议 1.0；`sync_core.sh --check`：27 个复用文件一致（C6 快照 416b05c） | 同左（本轮 C6 提交没有改复用文件） |
| 整片备份（git 忽略） | `build/backup/power_ux_20261213_s3`（sha cd77b765…，含 1f1b9934）、`…_s3_before_r2`（932aa444…，含 70be59b1）、`power_ux_20261215_s3_usblit`（665f1f97…，含 d532b86d）、`power_ux_20261216_s3_litonly`（4e87a39f…，含 a45cb178）；后两个目录另有新镜像回读 `app0_readback.bin` | `…_c6_run2`（a9791da4…，含 35cfc2a2）、`power_ux_20261215_c6_pins`（13f73555…，含 c5dc586c）、`…_c6_keep`（f190c264…）、`…_c6_flush`（c9d8d1d8…，含 dcb8e9df）、`…_c6_usjkick`（4917a1c9…，含 01ebf12e；另有新镜像回读 `app0_readback.bin`）、`power_ux_20261215_c6_usblit`（4e688e44…，含 f80676ed）、`power_ux_20261216_c6_litonly`（9a2a01fa…，含 fddf7ddc）；`power_ux_20261213_c6` 为失败的空目录 |

回滚：只写 app0，保留 NVS、文件系统（设置、配对、Wi-Fi、已装应用、手机令牌）。不要 USB 常亮：S3 写回 d532b86d…（`power_ux_20261215_s3_usblit` 备份的 app0 段），C6 写回 f80676ed…（`power_ux_20261215_c6_usblit`）。从对应备份的 `flash_8MB.bin` 截取 0x10000 起、长度为镜像大小的一段（或直接使用当时的构建产物），先核对 SHA-256，再 `esptool --chip esp32s3|esp32c6 write-flash 0x10000 <app.bin>`。写入前照常 chip-id、image-info、分区与启动槽检查。不要整片擦除。

## 5. 仍需人工确认 / 固件无法解决

需要人看、需要人按：
1. ~~S3 电池断电、轻点、开机~~：12-15 用户各做 1 次，结果见 §1（E2）。看到画面后又按了多久才松手没有记录；按键到上电复位的时间固件测不到。
2. S3 启动画面目视（无白闪，显示 STARTING / RELEASE PWR）、关机进度条和 LED 环观感：仍未做（电池开机时用户“没留意画面”）。
3. ~~C6-6 自然浅睡后 PLUS、BOOT 唤醒目视~~：12-15 各 1 次，“马上亮，画面正常”。
4. C6 PWR（ECJ23001）：插着 USB 时长按的行为；有电池时的行为（这块 C6 现在接着电池，见 §1 C6 开头）。数据手册未找到。
5. C6-4 极短唤醒按压；C6-6 中面板是被复位还是收到乱码；12-09 旧固件和 R-COOP-HANG 是否同源。
6. ~~USB 串口在浅睡后偶发失效的原因~~：已查明（C6-7，E2）。修复后 58 次强制睡眠中有 7 次端口复位，全部自动恢复；用户审核是否接受固件直接写 USJ 寄存器（d50b28f）。
7. IDF 断言 `spi_flash_munmap`（`c6-mmap-assert-forensics`）的原因未确定：OpenOCD 只读探测是否会扰动运行中的 C6，还是固件或 IDF 的竞争。10c5316 只去掉了逐帧映射，不能证明已修复；请用户决定是否保留这个改动。
8. 本轮自主测试期间，Mac 多次维护睡眠。以后无人值守的长测试应使用 `caffeinate -i -s`；需要人操作的测试也要开着（`usblit-r9` 拔插测试就因 Mac 中途睡着而无效）。
9. C6 USB 常亮的真机拔插：拔线约 10 min 后熄屏 → 插回保持黑屏 → 按 PLUS 亮。用户不想等，未做；S3 的对应项已做。
10. 用户审核 USB 常亮的改动（S3 94f24e5/f562bbe，C6 c5c3eb8/0b7a409），保留或回滚（§4）。

固件无法解决：
- C6 不能软件断电；S3 插着 USB 时不能断电；两板开机时按住 BOOT 都会进入下载模式（黑屏，需重新上电）；C6 固件看不到 PWR。
- 两板都只能通过 SOF 帧知道电脑在不在：只接充电器、或电脑睡着时，看起来都像“没接电脑”，按电池规则熄屏（C6 还会浅睡）。S3 的充电状态脚只在充电时有效，C6 没有 VBUS 检测脚。用户已决定：接着电脑时亮屏常亮，电脑回来不点亮黑屏（S3-7、C6-8）。
- 电脑睡着超过约 40 min 后 C6 会浅睡；电脑醒来时 C6 的 USB 硬件处于关闭状态，无法自己醒来，要按 PLUS / BOOT。若 macOS 在此期间放弃了这个口（C6-9），串口要重插 USB 才回来。
