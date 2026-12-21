#!/usr/bin/env python3
"""Bounded S3 practice check. USB automation, never two-board evidence."""
import argparse
import importlib.util
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("coop_peer", (ROOT / "c6-coop-reference/../tools/coop_peer.py").resolve())
peer = importlib.util.module_from_spec(spec)
spec.loader.exec_module(peer)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--port", required=True)
    ap.add_argument("--config", default="v4/2c851694", help="expected co-op config, as :info prints it")
    ap.add_argument("--levels", default="0,1,2", help="lobby levels to clear, comma separated")
    ap.add_argument("outdir", type=Path)
    args = ap.parse_args()
    args.outdir.mkdir(parents=True, exist_ok=False)  # retain every failed/aborted run
    d = peer.Dev(args.port, str(args.outdir))
    d.s.exclusive = True
    results = []

    def require(name, ok, detail=""):
        results.append(dict(name=name, ok=bool(ok), detail=detail))
        print(f"[{'PASS' if ok else 'FAIL'}] {name} {detail}", flush=True)
        if not ok:
            raise RuntimeError(name)

    def wait(pattern, timeout, start):
        return d.wait_line(pattern, timeout, start=start)

    try:
        d.pump(0.3)
        n = len(d.lines)
        d.send(":info\n", 0.3)
        require("ESP32-S3, flash/PSRAM 8 MB",
                any("ESP32-S3" in x and "flash 8388608 B, psram 8388608 B" in x for x in d.lines[n:]))
        require(f"configuration {args.config}",
                any(f"config {args.config}" in x for x in d.lines[n:]))
        for level in [int(x) for x in args.levels.split(",")]:
            for swap in (0, 1):
                n = len(d.lines)
                d.send(":home\n")
                d.send(":coop practice\n", 0.3)
                require("practice lobby", wait(r"phase \w+ -> lobby", 6, n) is not None)
                require("S3 Hello label", any("fw=s3-0.2.0" in x for x in d.lines[n:]))
                # New session starts in level 0 / swap 0. Never change settings outside lobby.
                for _ in range(level):
                    d.send(":coop level\n", 0.3)
                if swap:
                    d.send(":coop swap\n", 0.3)
                n = len(d.lines)
                d.status()
                expected = f"[S3LOBBY] level={level} swap={swap} "
                require(f"lobby level={level} swap={swap}",
                        any(x.startswith(expected) for x in d.lines[n:]), str(d.lines[n:]))
                n = len(d.lines)
                d.send(":coop autoplay on\n")
                name = ("relay", "bridge", "split")[level]
                got = wait(rf"\[COOP\] result level={name} .*record=practice", 100, n)
                require(f"{name} swap={swap} practice clear", got is not None, str(got))
                d.send(":coop autoplay off\n")
                d.send(":coop status\n")
                require("no restart/panic during round",
                        not any("[BOOT]" in x or "Guru Meditation" in x or "rst:" in x for x in d.lines[n:]))
                require("no duo result", not any("record=duo" in x for x in d.lines))
                d.send(":coop stop\n", 0.3)
        return 0
    except (RuntimeError, KeyboardInterrupt) as exc:
        print(f"[STOP] {exc}; no automatic retry", flush=True)
        return 1
    finally:
        d.send(":coop autoplay off\n")
        d.send(":coop stop\n")
        d.send(":home\n")
        d.send("m", 0.3)
        (args.outdir / "results.json").write_text(json.dumps(results, indent=2) + "\n")
        d.s.close()
        d.log.close()


if __name__ == "__main__":
    raise SystemExit(main())
