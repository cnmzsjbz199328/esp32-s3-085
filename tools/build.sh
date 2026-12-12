#!/usr/bin/env bash
# Compile Star Relay S3 for the ESP32-S3-LCD-0.85 and check the image.
#   bash tools/build.sh   -> build/StarRelayS3/StarRelayS3.ino.bin (+ merged/bootloader/partitions)
# Toolchain as the C6 project: arduino-cli + esp32 core 3.3.11 (stock SDK, not the
# C6's custom one), GFX Library for Arduino 1.6.7, FastLED 3.10.x.
set -euo pipefail
cd "$(dirname "$0")/.."
PY=${PY:-$HOME/.venvs/esp32-c6/bin/python}
OUT=${OUT:-build/StarRelayS3}
FQBN="esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashMode=qio,FlashSize=8M,PSRAM=opi,PartitionScheme=default_8MB"
bash tools/sync_core.sh --check || { echo "reused C6 files are out of date: run tools/sync_core.sh"; exit 1; }
mkdir -p "$OUT"
arduino-cli compile --fqbn "$FQBN" --build-property 'compiler.cpp.extra_flags=-DCOOP_BOARD_TAG="s3"' firmware/StarRelayS3 --output-dir "$OUT" --warnings default > "$OUT/compile.log" 2>&1 || { grep -E "error|Error" "$OUT/compile.log" | head -30; exit 1; }
grep -E "^Sketch uses|^Global variables" "$OUT/compile.log" || true
APP="$OUT/StarRelayS3.ino.bin"
# Read the S3 build's own partition table; never borrow the C6 OTA slot size.
"$PY" - "$OUT/StarRelayS3.ino.partitions.bin" "$APP" <<'PYINFO'
import pathlib, struct, sys
table, app = map(pathlib.Path, sys.argv[1:])
slots = []
data = table.read_bytes()
for offset in range(0, len(data), 32):
    if data[offset:offset + 2] != b"\xaaP":
        break
    _, kind, subtype, address, size, label, flags = struct.unpack_from("<HBBII16sI", data, offset)
    if kind == 0:
        slots.append(size)
if not slots:
    raise SystemExit("ERROR: no app partition in S3 table")
size = app.stat().st_size
print(f"app image: {size} bytes (S3 app slot: {min(slots)})")
if size > min(slots):
    raise SystemExit("ERROR: S3 app exceeds its partition")
PYINFO
INFO=$("$PY" -m esptool --chip esp32s3 image-info "$APP")
echo "$INFO" | grep "Chip ID: 9" >/dev/null || { echo "ERROR: not an ESP32-S3 image"; exit 1; }
echo "$INFO" | grep -E "Chip ID|Validation"
shasum -a 256 "$APP"
