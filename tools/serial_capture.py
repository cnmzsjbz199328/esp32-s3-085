#!/usr/bin/env python3
"""Foreground serial logs. stdin: 's3 :info', 'c6 :coop status', 'note text', 'quit'."""
import argparse
from datetime import datetime, timezone
from pathlib import Path
import select
import sys
import time
import serial


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--s3", required=True)
    ap.add_argument("--c6")
    ap.add_argument("--seconds", type=float, default=600)
    ap.add_argument("outdir", type=Path)
    args = ap.parse_args()
    if args.c6 == args.s3:
        ap.error("ports must differ")
    args.outdir.mkdir(parents=True, exist_ok=False)
    ports, logs = {}, {}
    try:
        for name in ("s3", "c6"):
            path = getattr(args, name)
            if path:
                # Set control lines before opening, matching the C6 screenshot tool.
                s = serial.Serial()
                s.port, s.baudrate, s.timeout = path, 115200, 0
                s.dtr, s.rts, s.exclusive = True, False, True
                s.open()
                s.dtr = False
                ports[name] = s
                logs[name] = (args.outdir / f"{name}.log").open("xb", buffering=0)
        with (args.outdir / "host.log").open("x", buffering=1) as host:
            def mark(text):
                host.write(datetime.now(timezone.utc).isoformat() + " " + text + "\n")
            mark(str({k: v.port for k, v in ports.items()}))
            end = time.monotonic() + args.seconds
            stdin_open = True
            while time.monotonic() < end:
                for name, s in ports.items():
                    data = s.read(4096)
                    if data:
                        logs[name].write(data)
                        sys.stdout.write(f"[{name}] " + data.decode("utf-8", errors="replace"))
                        sys.stdout.flush()
                if stdin_open and select.select([sys.stdin], [], [], 0)[0]:
                    line = sys.stdin.readline()
                    if not line:
                        stdin_open = False
                        continue
                    line = line.rstrip("\n")
                    mark(line)
                    if line == "quit":
                        break
                    name, _, cmd = line.partition(" ")
                    if name in ports:
                        ports[name].write((cmd + "\n").encode())
                time.sleep(0.01)
            mark("capture ended")
    finally:
        for s in ports.values():
            s.close()
        for log in logs.values():
            log.close()


if __name__ == "__main__":
    main()
