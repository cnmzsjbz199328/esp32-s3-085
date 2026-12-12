# Star Relay S3

ESP32-S3-LCD-0.85 firmware for the two-board co-op game "双星接力 / Star Relay". The partner device is the C6 Desk ([`esp32-c6`](../esp32-c6), GAMES → CO-OP).

Co-op plus a two-entry GAMES/SETTINGS desktop, based on C6 code. 27 C6 files are reused unchanged (game core, key/LED drivers, co-op service, screen and pixel art); this repo adds the S3 board layer, persistent settings, Wi-Fi provisioning and screen-off/wake.

Status 2026-12-12: both boards flashed with configuration v3/9ed99135. Single-board checks and real ESP-NOW workflow observations are recorded in [docs/08](docs/08_UX_IMPLEMENTATION_EVIDENCE.md). Full human two-level acceptance remains pending.

- Plan: [docs/00_PLAN.md](docs/00_PLAN.md)
- Board parameters: [docs/01_BOARD_FACTS.md](docs/01_BOARD_FACTS.md)
- Protocols: [docs/02_PROTOCOL_REFERENCES.md](docs/02_PROTOCOL_REFERENCES.md)
- Working notes for agents: [CLAUDE.md](CLAUDE.md)

```sh
bash tools/build.sh        # compile + checks
bash tools/host_tests.sh   # shared-core tests
bash tools/sync_core.sh    # after the C6 code changed
```


当前 UX 优化已获批准并实施：S3 首页 GAMES / SETTINGS；游戏直接配对、RELAY→BRIDGE 旅程；Wi-Fi/亮度/灯环/熄屏持久化设置。两端配置 v3/9ed99135 已烧录，旧 v2 不兼容。实测与待验见 [08](docs/08_UX_IMPLEMENTATION_EVIDENCE.md)，实施计划见 [07](docs/07_IMPLEMENTATION_PLAN.md)。S3 已连入 Wi-Fi，重启重连与游戏归还已验证；手机网页配网入口、真人与实体观感仍待确认。

2026-12-13：固定双主角 NOVA/ECHO 与关卡连续性已优化，审核/计划见 [09](docs/09_CHARACTER_CONTINUITY_PLAN.md)，实机截图、版本与当前C6补丁待更新状态见 [10](docs/10_CHARACTER_CONTINUITY_EVIDENCE.md)。
