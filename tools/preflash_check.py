#!/usr/bin/env python3
"""Pre-flash checks for an app-only update of one board (S3 or C6).

  preflash_check.py --board s3|c6 --port P --new APP.bin --partitions NEW_PARTS.bin
                    --old-app-sha SHA --old-app-size N --backup DIR --log DIR

Runs esptool chip-id, reads the whole 8 MB flash into DIR/flash_8MB.bin, then
checks from that backup: the partition table equals the new build's, the boot
slot (otadata) is app0, the app0 region holds the expected old image, and the
new image's chip ID. Prints a JSON manifest; exits 1 on any mismatch. Writes
nothing to the board.
"""
import argparse
import hashlib
import json
import struct
import subprocess
import sys
from pathlib import Path

PY = str(Path.home() / ".venvs/esp32-c6/bin/python")
CHIP = {"s3": ("esp32s3", "ESP32-S3", "Chip ID: 9"), "c6": ("esp32c6", "ESP32-C6", "Chip ID: 13")}


def esptool(chip, port, args, log):
    r = subprocess.run([PY, "-m", "esptool", "--chip", chip, "--port", port] + args, capture_output=True, text=True)
    Path(log).write_text(r.stdout + r.stderr + f"\n[exit {r.returncode}]\n")
    return r.returncode, r.stdout + r.stderr


def parts(blob):
    out = []
    for off in range(0, len(blob), 32):
        e = blob[off:off + 32]
        if e[:2] != b"\xaaP":
            break
        _, kind, sub, addr, size, label, _ = struct.unpack("<HBBII16sI", e)
        out.append(dict(kind=kind, sub=sub, addr=addr, size=size, label=label.rstrip(b"\0").decode()))
    return out


def ota_slot(otadata):
    # Two 32-byte select entries at 0 and 0x1000: seq (u32) ... crc. All 0xFF = never set = app0.
    seqs = []
    for base in (0, 0x1000):
        seq = struct.unpack_from("<I", otadata, base)[0]
        if seq != 0xFFFFFFFF:
            seqs.append(seq)
    return "otadata blank -> app0" if not seqs else f"seq {max(seqs)} -> app{(max(seqs) - 1) % 2}"


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--board", choices=CHIP, required=True)
    ap.add_argument("--port", required=True)
    ap.add_argument("--new", type=Path, required=True)
    ap.add_argument("--partitions", type=Path, required=True)
    ap.add_argument("--old-app-sha", required=True)
    ap.add_argument("--old-app-size", type=int, required=True)
    ap.add_argument("--backup", type=Path, required=True)
    ap.add_argument("--log", type=Path, required=True)
    a = ap.parse_args()
    chip, name, chip_id = CHIP[a.board]
    a.backup.mkdir(parents=True, exist_ok=False)
    a.log.mkdir(parents=True, exist_ok=True)
    m = dict(board=a.board, port=a.port)
    ok = True

    rc, out = esptool(chip, a.port, ["chip-id"], a.log / f"{a.board}-chip-id.txt")
    m["chip_id_ok"] = rc == 0 and f"Connected to {name}" in out
    m["mac"] = next((l.split()[-1] for l in out.splitlines() if l.startswith("MAC:")), None)
    ok &= m["chip_id_ok"]

    img = a.backup / "flash_8MB.bin"
    rc, out = esptool(chip, a.port, ["--baud", "921600", "read-flash", "0", "0x800000", str(img)],
                      a.log / f"{a.board}-backup.txt")
    blob = img.read_bytes() if img.exists() else b""
    m["backup_ok"] = rc == 0 and len(blob) == 0x800000
    m["backup_sha256"] = hashlib.sha256(blob).hexdigest() if blob else None
    ok &= m["backup_ok"]
    if not m["backup_ok"]:
        print(json.dumps(m, indent=1))
        return 1

    board_parts = parts(blob[0x8000:0x9000])
    new_parts = parts(a.partitions.read_bytes())
    m["partition_matches"] = board_parts == new_parts
    app0 = next((p for p in board_parts if p["label"] == "app0"), None)
    otadata = next((p for p in board_parts if p["kind"] == 1 and p["sub"] == 0), None)
    m["app0"] = hex(app0["addr"]) if app0 else None
    m["app0_size"] = app0["size"] if app0 else None
    m["boot_slot"] = ota_slot(blob[otadata["addr"]:otadata["addr"] + 0x2000]) if otadata else "no otadata"
    old = blob[app0["addr"]:app0["addr"] + a.old_app_size] if app0 else b""
    m["old_app_sha256"] = hashlib.sha256(old).hexdigest()
    m["old_app_matches_expected"] = m["old_app_sha256"] == a.old_app_sha
    new = a.new.read_bytes()
    m["new_app_sha256"] = hashlib.sha256(new).hexdigest()
    m["new_app_size"] = len(new)
    m["new_fits_app0"] = bool(app0) and len(new) <= app0["size"]
    info = subprocess.run([PY, "-m", "esptool", "--chip", chip, "image-info", str(a.new)], capture_output=True,
                          text=True)
    (a.log / f"{a.board}-image-info.txt").write_text(info.stdout + info.stderr)
    m["new_chip_id_ok"] = chip_id in info.stdout and "(valid)" in info.stdout
    ok &= m["partition_matches"] and m["app0"] == "0x10000" and m["boot_slot"].endswith("app0") \
        and m["new_fits_app0"] and m["new_chip_id_ok"] and m["old_app_matches_expected"]
    m["old_app_note"] = "matches the expected previous image" if m["old_app_matches_expected"] else \
        "DIFFERS from the expected previous image: stop and look before writing"
    m["all_ok"] = bool(ok)
    print(json.dumps(m, indent=1))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
