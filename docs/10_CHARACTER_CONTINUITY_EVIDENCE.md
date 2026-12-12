# 固定双主角与关卡连续性：实施结果

2026-12-13（Australia/Adelaide）。审核与计划见 [09](09_CHARACTER_CONTINUITY_PLAN.md)。

## 审核结论与优化

旧版已共用宇航员绘制模板，但形象取决于“本机/同伴”，同一玩家在两端颜色/轮廓不同；BRIDGE建桥者缺少持续肖像，关卡之间仍以通用通关卡片/大厅/倒计时拼接。因此仅部分达到固定双主角冒险的要求。

本轮实现：

- 固定 **NOVA（青色、天线）**、**ECHO（琥珀色、背包）**。强类型Hero取代bool local；身份由稳定slot决定，YOU只是独立文字。换关、跑/建职责交换、重玩先手翻转不改造型。相同伙伴重连保持MAC排序；更换伙伴的新会话可重新分配操作者，但角色造型仍是这一对。
- RELAY本机仍在左侧，但两端同一slot现在画同一主角。BRIDGE跑者按真实runner slot绘制，建桥者持续出现在控制台肖像，名字/角色职责明确；不新增第二个地面可控对象或额外前瞻。
- RELAY存在同一扇舱门；真实提交能量后，通电导线/舱门亮起、两人汇合并走向桥区。等待双方继续仍留在场景；下一关既有倒计时中从同一舱门入场，不新增菜单或强制过场时长。
- 入口舱门锚定世界坐标，随原摄像机移出视野。只在倒计时做入场表现，开局恢复原核心坐标；最终合力完成仍是原来的两位主角。
- 等待页离线/时钟未就绪保留明确提示；未将视觉动画用作ready、开局、进度、碰撞或关卡推进条件。

C6先提交 `4ca7c1c`（固定身份/连续场景/像素测试），再提交 `416b05c`（等待页离线提示与初次姓名行距）。S3同步为 `f38cc38`、`bc62db6`。没有改动core/coop；仍是协议1.0、配置v3/9ed99135，核心树 SHA-256：
`389f6731d1cd9acf40f6bc003c96197eb3c64348cc1a71a9dcab07f305004308`。

## 构建、备份和板上版本

已重新核对两仓库及USB枚举：S3 main@9662c69 / C6 feat/miniapp-platform@1810a2d为本轮基线；C6原有未跟踪AGENTS.md保留。S3端口/dev/cu.usbmodem21201、MAC10:51:db:39:7f:60；C6端口/dev/cu.usbmodem211301、MACb0:a6:04:8a:ce:dc。

烧录前重新chip-id确认两芯片、各备份完整8MB，位于忽略目录 `build/backup/continuity_20261213_{s3,c6}/`。板上旧app确为上一轮r2（S3 965d5324… / C6 9505573d…）；各自分区表与新构建一致。证据 `logs/continuity_20261213/device/preflash-manifest.json`，备份NVS/凭据不提交。

第一构建两端仅写app0（各自0x10000），均退出0、Hash of data verified。第二构建r2增加关间离线提示后，S3写入通过；**C6在写入前连接失败，没有写入r2**。两端当前都已具备固定双主角/连续场景，C6最后一处离线提示补丁尚待更新。

| 镜像 | 大小 / Chip ID | SHA-256与状态 |
|---|---|---|
| S3 当前r2 | 1 108 064 B / 9 | 1f1b993452f62c6f9885276bd8c74472cff691042487725c7c97144279cbca43，已写入校验通过 |
| C6 当前第一构建 | 1 951 856 B / 13 | 35cfc2a2671cdf28820022dd7e72b94fd166ade76aa623439b0ecf9837b12eb4，已写入校验通过 |
| C6 r2候选 | 1 951 504 B / 13 | 8011bd87c1b63caf93e93aaaac8f6c104bab0a0b35033b9f3d5efd9103ca7674，已构建，未写入 |
| S3 第一构建 | 1 108 016 B / 9 | 740f553c8093ccff076d08ecc0075ff0fa2d76fb1f2f339c7330277b8fa32c41，后由r2取代 |

构建/写入原文在 logs/continuity_20261213/{s3,c6}-build-{first,r2}.txt、device/*-image-info*.txt、*-flash*.txt。两端构建均未发现warning行。没有整片擦除、没有写入C6镜像/分区给S3，没有更改board.h。

## E1 验证及首轮测试失败

`host-first.txt`：新增51项像素测试中16项失败，原文件保留。比较区域包含了跳跃时抬臂触及的颈部行，把允许变化的手臂当作固定头盔。修正为真实头盔区域（foot-20至foot-10），仍保留独立的天线/背包/颜色断言。

修正后 `host-helmet-region-fixed.txt`：全套主机通过；角色像素51/51、会话390项。覆盖：bool不能隐式选Hero、NOVA/ECHO造型可辨、不同观察者与站立/跑步/跳跃头盔不变、建桥肖像仍同一身份、舱门通电与转场。未修改核心测试或放宽旅程状态断言来换绿。

生产函数的原生128×128研究帧在 [continuity-20261213](design/continuity-20261213/README.md)，宿主导出工具UBSan执行，不是将AI概念图缩小。研究帧不冒充完整固件截图。

## E2 实机结果

### S3板内旅程（第一构建）

`logs/continuity_20261213/journey-first/`：**24/24，退出0**。完整原文、场景脚本、结果JSON和summary均保留。截图不只靠肉眼判断，还解析实机PNG像素检查固定头盔颜色：

- [RELAY本机ECHO/同伴NOVA](../logs/continuity_20261213/journey-first/relay-echo-view.png)。
- [通电、汇合、等待继续](../logs/continuity_20261213/journey-first/powered-link-continue.png)。
- [同一舱门进入BRIDGE](../logs/continuity_20261213/journey-first/bridge-entry-countdown.png)。
- [NOVA跑、ECHO建桥](../logs/continuity_20261213/journey-first/bridge-nova-runs-echo-builds.png)。
- [交换职责：ECHO跑、NOVA建桥](../logs/continuity_20261213/journey-first/bridge-echo-runs-nova-builds.png)。
- [同一对主角完成](../logs/continuity_20261213/journey-first/together-fixed-cast.png)、[重玩仍为原身份](../logs/continuity_20261213/journey-first/replay-echo-view.png)。

RELAY 16 028 ms、BRIDGE 39 469 ms，均record=practice。继续前确实停留在等待场景；重玩后first=1，ECHO仍是ECHO。61个CPF窗口序号0–60连续，全部窗口最低31.0FPS，29个未暂停playing窗口最低31.68FPS；render最大3.753ms、flush最大8.382ms。无BOOT/panic/rst。只是单板机器人/autoplay证据，不是双机通关。

### 真实无线双端身份（第一构建）

`logs/continuity_20261213/radio-identity-first/`：**11/11，退出0**。记住的伙伴自动开局、相同session/epoch、真实双向收包、双端暂停；未开启autoplay或crx，未宣称duo通关。

- [S3视角：本机NOVA，右侧ECHO](../logs/continuity_20261213/radio-identity-first/s3/identity-relay.png)。
- [C6视角：本机ECHO，右侧NOVA](../logs/continuity_20261213/radio-identity-first/c6/identity-relay.png)。

实际PNG取色证明：S3左侧角色与C6右侧同色同身份；反向亦然，解决了原来随观察者换色的问题。共同session1229020215，开局epoch2/暂停epoch3。结束C6连回Laban，S3恢复STA、IP192.168.0.111。

## 后续更新失败与当前待验

- `device/c6-flash-r2.txt`：C6在Connecting阶段报No serial data received，退出2，无写入。USB仍枚举；串口与HTTP均无回应。单次 `--before usb-reset chip-id` 诊断亦未恢复，原文c6-usb-reset-diagnostic.txt保留。不能确定是睡眠、USB/供电状态或挂起，不归因于角色绘制。
- 在完整核对连接失败之前已启动的 `radio-identity-r2` 验证也失败（C6无状态返回），1项0通过，未重跑改判。前一轮真实无线11/11仍只属于第一构建。后续运行必须使用新目录，并待C6恢复后重新确认身份再补写。
- 已请求用户轻按PLUS唤醒，必要时BOOT重插。C6最后的离线提示补丁和该异常恢复后验证仍待，不冒充双端最终r2完成。
- 两位角色/转场已通过代码和截图检查；是否足够自然、实体屏幕观感与手感仍待用户试玩确认。真人两关双角色完整通关、长测与历史LCD/LED/PWR/手机网页配网待验项不被追认。

所有改动本地逐文件提交，没有推送或创建远端。旧失败、首次测试失败与本轮中止/连接失败均保留。
