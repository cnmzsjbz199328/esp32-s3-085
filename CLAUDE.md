# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this repo is

**Star Relay S3**: the ESP32-S3 side of the two-board co-op game "双星接力 / Star Relay", for the Waveshare **ESP32-S3-LCD-0.85** (ESP32-S3-PICO-1-N8R8, GC9107 128×128, 3 keys, 8 WS2812B, power latch). The other side is the C6 Desk in the sibling repo `../esp32-c6` (GAMES → CO-OP). Goal: C6 plan 40's P6, real two-board play over ESP-NOW.

Scope approved by the user (2026-12-12): **co-op plus a two-entry GAMES/SETTINGS desktop**, based on C6 code. Includes persistent display/LED settings, Wi-Fi provisioning and screen-off/wake; no Lua apps, store or general C6 management page. See docs/06 and docs/07.

Status (2026-12-12): approved UX implemented and both boards flashed (config v3/9ed99135). Current evidence: docs/08_UX_IMPLEMENTATION_EVIDENCE.md. Earlier single-board baseline follows for history: S3 identified (MAC 10:51:db:39:7f:60), full 8 MB flash backed up, own S3 firmware written and independently read-verified (E2). Flash/PSRAM are both 8 MB. Four practice combinations, USB peer 27/27 and pause/exit/radio smoke checks passed (E2). Physical display/keys/LEDs await user confirmation; no two-board evidence. See docs/05_DEVICE_EVIDENCE.md.

## Layout

```
firmware/StarRelayS3/StarRelayS3.ino   main: power latch first, loop, serial console (same commands as the C6)
firmware/StarRelayS3/src/              same relative layout as C6 Desk/DeskOS/src
  C6_SNAPSHOT.txt                      C6 commit + hashes of the 27 reused files
  core/coop/*, core/led_fx.*, core/gesture.h, hal/buttons.*, hal/leds.*, hal/display.h,
  ui/ui.h, ui/screens.h, ui/coop_screen.cpp, sys/coop_link.*, sys/net.h, sys/settings.h, sys/web.h
                                       ^ REUSED UNCHANGED from the C6: never edit here
  hal/board.h                          S3 pins, C6 macro names        (S3-specific)
  hal/display_s3.cpp                   GC9107 behind hal/display.h    (S3-specific)
  ui/ui_s3.cpp, ui/home_s3.*           trimmed screen stack/keys, home (S3-specific)
  sys/net_s3.cpp, sys/settings_s3.cpp  radio on/off for co-op, NVS     (S3-specific)
docs/00_PLAN.md                        phases S0–S4, decisions, C6 differences
docs/01_BOARD_FACTS.md                 board parameters with sources and confidence tags
docs/02_PROTOCOL_REFERENCES.md         co-op protocol pointer + esp32_test BLE protocol summary
tools/sync_core.sh [--check]           copy/check the reused C6 files
tools/build.sh                         compile + Chip ID 9 check
tools/host_tests.sh                    reused-file check + C6 host tests + golden bytes
c6-coop-reference -> ../esp32-c6/Desk/coop_handoff   (made by the C6 repo's Desk/tools/link_coop_s3.py)
```

## Rules

- **Reused C6 files are read-only here.** Fix or change them in the C6 repo (`Desk/DeskOS/src/...`), commit there, then `bash tools/sync_core.sh`. The shared core is a protocol contract: changes go through C6 `Desk/docs/42_COOP_PROTOCOL.md` with a protocol/config version bump, and both firmwares are rebuilt and retested. `tools/build.sh` refuses to build when the copies drift.
- **Board values only from `firmware/StarRelayS3/src/hal/board.h`** (sources and tags in `docs/01_BOARD_FACTS.md`). Never take pins, panel parameters, partitions, flash addresses or `.bin` files from the C6 project. An S3 image is Chip ID 9, a C6 image Chip ID 13: check with `esptool image-info` before flashing.
- `setup()` must drive the power latch (GPIO2) HIGH before anything else.
- BOOT (GPIO0) is a strapping pin: never design a boot-time "hold BOOT" gesture.
- Evidence levels as in the C6 project: E0 design, E1 build/host tests, E2 single-board on device, E3 continuous/fault runs. Simulations, the practice bot, autoplay and the USB test link are never two-board evidence. The implementer does not sign off their own phase; failures stay recorded.
- Before the first flash of a new board: identify the chip (`esptool chip-id`) and back up the whole 8 MB flash (it may carry the esp32_test firmware).
- Comments in English; docs may be Chinese (same as the C6 project).

## Commands

```sh
bash tools/sync_core.sh          # refresh the reused C6 files (records the C6 commit)
bash tools/build.sh              # -> build/StarRelayS3/StarRelayS3.ino.bin, checks Chip ID 9
bash tools/host_tests.sh         # shared-core tests (run in the C6 repo)
# flash later (app at 0x10000 with the default_8MB table, or the merged image at 0x0 on a first install):
~/.venvs/esp32-c6/bin/python -m esptool --chip esp32s3 --port /dev/cu.usbmodemXXXX write-flash 0x0 build/StarRelayS3/StarRelayS3.ino.merged.bin
```

No reset key on this board: hold BOOT, replug USB, release BOOT to enter the ROM downloader. Serial is the native USB-Serial/JTAG (`CDCOnBoot=cdc`). Day-one checks: `:info`, `:keys`, `:lcdcal`, `:ledfx marker N`, `:coop practice` + `:coop autoplay on`. The C6 test tools (`../esp32-c6/Desk/tools/coop_peer.py`, `Desk/test/coop_device_test.py`) speak the same serial commands.

## Sources

- Board facts: user's repo <https://github.com/cnmzsjbz199328/esp32_test> (commit 9cb86e9, `boards/lcd_085/`). That repo's `pio run -e lcd_085` self-test is a good independent hardware check.
- Co-op: C6 `Desk/docs/40` plan, `41` S3 guide, `42` protocol, `43` evidence, `44` review (via `c6-coop-reference/C6_DOCS/`).

## Approved UX implementation

Core config v3/9ed99135 adds a host-authoritative optional RELAY→BRIDGE journey. Product entry starts radio search directly; diagnostic practice/USB keep manual lobby controls. `ui/coop_art.h` is the 27th reused file, authored/committed in C6. New builds are flashed on both boards; desktop/practice/USB and real-radio workflow observations are recorded in docs/08. Full human two-level acceptance remains pending. This turn is authorized to flash both identified boards after backup/image/partition checks.

## Fixed-cast / chapter continuity (2026-12-13)

See docs/09 (audit/plan) and docs/10 (current evidence). Hero identity derives from stable Session slot: slot0=NOVA (cyan antenna), slot1=ECHO (amber backpack). Viewer/local flag and runner/builder task must never select the skin. YOU is a separate label. Keep the same cast in gameplay, portraits, handoff, countdown and replay. Cosmetic time must never advance Session or readiness.

At the time, S3 had the r2 continuity build and the C6 offline-prompt patch failed to flash (C6 asleep). Preserve the failed flash and failed r2 radio test. Superseded by the power round below: every C6 image since c5dc586c includes that patch (416b05c), and radio-power-r2 passed 17/17.

## Power, wake and power-off UX (2026-12-13 to 12-16)

See docs/12 (audit, root causes S3-1..7, C6-1..9) and docs/13 (evidence, player operation table, hashes, rollback, pending items). On-board apps: S3 `334ede56…` (f562bbe), C6 `652003e5…` (C6 0b7a409), both read back. USB keep-on (user's choice, S3-7/C6-8): while a computer sends USB SOF frames a lit screen never turns off on its own (C6 never light-sleeps); losing the host restarts the idle clock; a returning host does not light a dark screen (a sleeping Mac's maintenance wakes every ~15 min would keep it lit all night). A bare charger is invisible to firmware. C6-9: macOS disables the port after ~8 s of failed addressing while a C6 sleeps; only a replug brings serial back, so esptool during a forced sleep is opt-in (`--esptool-in-sleep`). C6-7: after a light sleep in which the Mac reset the port, USB serial output stalled (lost WR_DONE); the C6 now re-commits it itself (`usj_kicks`). An IDF `spi_flash_munmap` assert seen once during a live OpenOCD probe is unexplained; do not attach gdb to a running C6 (OpenOCD then resets the CPU). Unattended Mac runs: the Mac maintenance-sleeps, so wrap long device runs in `caffeinate -i -s` and check `pmset -g log` before blaming a board for a multi-minute gap. S3 PWR rule: the press that powers on or wakes the screen never powers off; it must be released first; hold 2 s on a lit screen to power off; on USB the latch is re-held 0.8 s after release. C6: no light sleep while a USB host sends SOF; a light-sleep wake used to show a lit backlight over a black picture until a power cycle (SDK `CONFIG_ESP_SLEEP_GPIO_RESET_WORKAROUND` floats the LCD pins), fixed by keeping 8 outputs driven (`sleep_isolated` in `:power-status`). Canvas screenshots cannot show the panel state. S3 battery power-off, tap and power-on and C6 PLUS/BOOT wake after a natural sleep were done by the user on 12-15. Still pending: S3 boot-screen visuals, C6 PWR (ECJ23001; this C6 now has a battery), the C6 unplug/replug keep-on check, and the user's review of the C6 changes and of the USB keep-on.

## Chapter 1 "THE SPLIT" (2026-12-19)

Design docs/15, evidence docs/16. Shared core config **v4/2c851694** (protocol still 1.0, golden bytes unchanged): `LEVEL_SPLIT=2`, prologue + section 1 HOLD + section 2 LET GO; sections 3-5 not built. Each player's A key acts only on the partner's corridor (bridge over a gap, wall at a wall post); edges apply 12 ticks later, host judges at the confirmed tick. Product entry plays only SPLIT; RELAY/BRIDGE stay in the diagnostic lobby. C6 commits 7e67d64 + 7474954 on local branch `feat/coop-chapter1` (not pushed); S3 side uncommitted. On-board apps now S3 `e0d36d1b…`, C6 `a714a73e…` (both read back); this supersedes the power round's on-board hashes, and the S3 no longer has MUSE (rollback paths in docs/16 §7; roll both boards back together, v3 and v4 do not interoperate). Evidence: host tests pass, S3 practice 6/6, real-radio `tools/radio_split.py` 23/23 with USB-injected keys. Human two-board play is still pending. When the Mac sleeps the C6 light-sleeps and needs PLUS/BOOT before esptool works.
