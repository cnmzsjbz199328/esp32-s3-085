# Star Relay S3

ESP32-S3-LCD-0.85 firmware for the two-board co-op game "双星接力 / Star Relay". The partner device is the C6 Desk ([`esp32-c6`](../esp32-c6), GAMES → CO-OP).

Co-op only, built from the C6 code: 26 C6 files are reused unchanged (shared game core, key and LED drivers, co-op service and screen); this repo adds the S3 board layer (GC9107 display, pins, power latch) and a small UI shell.

Status 2026-12-12: preparation. Compiles for the ESP32-S3 (Chip ID 9). **Not yet run on a board**; no two-board result exists.

- Plan: [docs/00_PLAN.md](docs/00_PLAN.md)
- Board parameters: [docs/01_BOARD_FACTS.md](docs/01_BOARD_FACTS.md)
- Protocols: [docs/02_PROTOCOL_REFERENCES.md](docs/02_PROTOCOL_REFERENCES.md)
- Working notes for agents: [CLAUDE.md](CLAUDE.md)

```sh
bash tools/build.sh        # compile + checks
bash tools/host_tests.sh   # shared-core tests
bash tools/sync_core.sh    # after the C6 code changed
```
