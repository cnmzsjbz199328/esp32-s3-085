#!/usr/bin/env python3
"""Foreground serial logs. stdin: 's3 :info', 'c6 :coop status', 'note text',
'reopen c6' (close and reopen one port, no reset), 'quit'.

Writes OUTDIR/{s3,c6}.log (raw bytes), OUTDIR/host.log (commands/notes) and
OUTDIR/timeline.log (every device line with the host UTC time it arrived).
stdin is read unbuffered, so commands can be fed through a FIFO one at a time.
A port that disappears (board unplugged) is reopened when it comes back.
A line cut off by a port change is written out on its own, marked as partial.
"""
import argparse
from datetime import datetime, timezone
import os
from pathlib import Path
import select
import sys
import time
import serial


def stamp():
    return datetime.now(timezone.utc).isoformat()


def open_port(path):
    # Set control lines before opening, matching the C6 screenshot tool (no reset).
    s = serial.Serial()
    s.port, s.baudrate, s.timeout = path, 115200, 0
    s.dtr, s.rts, s.exclusive = True, False, True
    s.open()
    s.dtr = False
    return s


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
    paths = {n: getattr(args, n) for n in ("s3", "c6") if getattr(args, n)}
    ports, logs, partial, retry = {}, {}, {}, {}
    for name, path in paths.items():
        ports[name] = open_port(path)
        logs[name] = (args.outdir / f"{name}.log").open("xb", buffering=0)
        partial[name] = b""
    with (args.outdir / "host.log").open("x", buffering=1) as host, \
            (args.outdir / "timeline.log").open("x", buffering=1) as tl:
        def mark(text):
            host.write(stamp() + " " + text + "\n")
            tl.write(stamp() + " [host] " + text + "\n")

        def drop_port(name):
            # Never join bytes from before and after a port change into one line.
            if partial[name]:
                text = partial[name].decode("utf-8", errors="replace").rstrip("\r")
                tl.write(f"{stamp()} [{name}] {text} [partial line: no newline before the port change]\n")
                partial[name] = b""
            try:
                ports[name].close()
            except Exception:
                pass
            ports[name] = None
        mark(str(paths))
        end = time.monotonic() + args.seconds
        fd, stdin_open, pending = sys.stdin.fileno(), True, b""
        try:
            while time.monotonic() < end:
                for name in list(paths):
                    s = ports.get(name)
                    if s is None:
                        if time.monotonic() >= retry[name]:
                            try:
                                ports[name] = open_port(paths[name])
                                mark(f"{name} port reopened")
                            except Exception:
                                retry[name] = time.monotonic() + 1.0
                        continue
                    try:
                        data = s.read(4096)
                    except Exception as e:
                        mark(f"{name} port lost: {e!r}")
                        drop_port(name)
                        retry[name] = time.monotonic() + 1.0
                        continue
                    if data:
                        logs[name].write(data)
                        partial[name] += data
                        while b"\n" in partial[name]:
                            line, partial[name] = partial[name].split(b"\n", 1)
                            text = line.decode("utf-8", errors="replace").rstrip("\r")
                            tl.write(f"{stamp()} [{name}] {text}\n")
                            print(f"[{name}] {text}", flush=True)
                if stdin_open and select.select([fd], [], [], 0)[0]:
                    chunk = os.read(fd, 4096)
                    if not chunk:
                        stdin_open = False
                    pending += chunk
                    while b"\n" in pending:
                        raw, pending = pending.split(b"\n", 1)
                        line = raw.decode("utf-8", errors="replace").rstrip("\r")
                        mark(line)
                        if line == "quit":
                            end = 0
                            break
                        name, _, cmd = line.partition(" ")
                        if name == "reopen" and ports.get(cmd) is not None:
                            drop_port(cmd)
                            retry[cmd] = time.monotonic() + 0.3
                        elif ports.get(name) is not None:
                            ports[name].write((cmd + "\n").encode())
                time.sleep(0.005)
            mark("capture ended")
        finally:
            for s in ports.values():
                if s is not None:
                    s.close()
            for log in logs.values():
                log.close()


if __name__ == "__main__":
    main()
