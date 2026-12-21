#!/usr/bin/env python3
"""Bounded real ESP-NOW check of chapter 1 "THE SPLIT" (config v4).

USB-injected key presses (d/u = A down/up, b/B = B click/hold) over the real
radio between the S3 and the C6. No bot, no autoplay, no :crx. It never reaches
a level clear, so no duo result can be recorded. This is not human two-board
acceptance: nobody looks at the screens or plays.
"""
import argparse
import importlib.util
import json
import re
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("coop_peer", (ROOT / "c6-coop-reference/../tools/coop_peer.py").resolve())
peer = importlib.util.module_from_spec(spec)
spec.loader.exec_module(peer)

C6_MAC = "b0a6048acedc"
CONFIG = "v4/2c851694"

ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument("--s3", required=True)
ap.add_argument("--c6", required=True)
ap.add_argument("outdir", type=Path)
args = ap.parse_args()
if args.s3 == args.c6:
    ap.error("ports must differ")
root = args.outdir
root.mkdir(parents=True, exist_ok=False)  # keep every failed or aborted run
for k in ("s3", "c6"):
    (root / k).mkdir()
dev = {}
res = []


def pump(sec):
    end = time.monotonic() + sec
    while time.monotonic() < end:
        for d in dev.values():
            d.pump(0.015)


def send(name, text):
    dev[name].send(text + "\n", 0.05)
    pump(0.10)


def check(name, ok, detail=""):
    res.append(dict(name=name, ok=bool(ok), detail=str(detail)))
    print(("PASS" if ok else "FAIL"), name, detail, flush=True)
    if not ok:
        raise RuntimeError(name)


def note(name, detail):
    res.append(dict(name=name, note=str(detail)))
    print("NOTE", name, detail, flush=True)


def states():
    return {k: d.status() for k, d in dev.items()}


def hashes():
    """(mismatches, checks) from the latest status of each board."""
    out = {}
    for k, d in dev.items():
        n = len(d.lines)
        d.send(":coop status\n", 0.3)
        for t in d.lines[n:]:
            m = re.search(r"hash=(\d+)/(\d+)", t)
            if m:
                out[k] = (int(m.group(1)), int(m.group(2)))
                break
    return out


def wait_all(pred, timeout):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        st = states()
        if all(pred(s) for s in st.values()):
            return st
        pump(0.2)
    return None


def phase_is(*names):
    return lambda s: s.get("phase_name") in names


def shots(tag):
    for k, d in dev.items():
        d.screenshot(f"{tag}.png")


try:
    for name, port in [("s3", args.s3), ("c6", args.c6)]:
        d = peer.Dev(port, str(root / name))
        d.s.exclusive = True
        dev[name] = d
        send(name, ":coop stop")
        send(name, ":home")
        send(name, ":coop open")
    pump(1.5)
    for k, d in dev.items():
        line = next((x for x in d.lines if x.startswith("[COOP] start mode=radio")), None)
        check(f"{k} real radio, config {CONFIG}", line is not None and f"config={CONFIG}" in line, line)

    st = states()
    if st["s3"].get("phase_name") == "discover" and st["c6"].get("phase_name") == "discover":
        send("s3", f":coop invite {C6_MAC}")
        pump(0.6)
        if states()["c6"].get("phase_name") == "invited":
            send("c6", "a")
    st = wait_all(phase_is("playing"), 15)
    check("product entry pairs and starts the chapter", st is not None, st)
    check("MAC ordering: S3 hosts", st["s3"].get("host") == 1 and st["c6"].get("host") == 0, st)
    check("same nonzero session and epoch",
          st["s3"].get("session", 0) != 0 and st["s3"].get("session") == st["c6"].get("session")
          and st["s3"].get("epoch") == st["c6"].get("epoch"), st)
    check("journey runs SPLIT from the prologue", all(s.get("level") == 2 and s.get("seg") == 0 for s in st.values()), st)
    check("actual radio receive on both", all(s.get("rx_queued", 0) > 0 for s in st.values()), st)
    shots("01-prologue")

    # Nobody holds: both runners must stop at their lamps.
    pump(4.0)
    st = states()
    check("prologue does not finish without keys", all(s.get("phase_name") == "playing" and s.get("seg") == 0 for s in st.values()), st)
    shots("02-at-lamps")

    send("c6", "b")
    st = wait_all(phase_is("paused"), 8)
    check("C6 B pauses both", st is not None, st)
    shots("03-paused")
    send("c6", "a")
    pump(0.8)
    st = states()
    check("one player cannot resume alone", all(s.get("phase_name") == "paused" for s in st.values()), st)
    send("s3", "a")
    st = wait_all(phase_is("playing"), 10)
    check("both players resume, still the prologue", st is not None and all(s.get("seg") == 0 for s in st.values()), st)

    # Each key lights the other player's lamp: only both holds finish the prologue.
    send("s3", "d")
    pump(3.0)
    st = states()
    check("one hold alone does not finish the prologue", all(s.get("seg") == 0 for s in st.values()), st)
    shots("04-one-lamp")
    send("c6", "d")
    t0 = time.monotonic()
    st = wait_all(lambda s: s.get("seg") == 1, 20)
    check("both holds cross the radio and finish the prologue", st is not None, st)
    note("prologue clear after the second hold (s, incl. polling)", round(time.monotonic() - t0, 1))
    send("s3", "u")
    send("c6", "u")
    shots("05-section1-start")

    # Section 1: a few holds and releases from each side, then compare hashes.
    st = wait_all(phase_is("playing"), 10)
    check("section 1 playing on both", st is not None, st)
    for who in ("c6", "s3", "c6", "s3"):
        send(who, "d")
        pump(1.2)
        send(who, "u")
        pump(0.6)
    shots("06-section1-mid")
    h = hashes()
    check("client hash checks ran with no mismatch", h.get("c6", (1, 0))[0] == 0 and h.get("c6", (0, 0))[1] > 0, h)
    check("host reports no mismatch", h.get("s3", (1, 0))[0] == 0, h)
    st = states()
    note("section 1 status", {k: {f: s.get(f) for f in ("phase_name", "seg", "attempt", "sync", "late_events", "catchup", "retx")} for k, s in st.items()})

    send("c6", "B")
    pump(1.5)
    st = states()
    check("single C6 B hold leaves", any('stop mode=radio why="B hold: leave"' in x for x in dev["c6"].lines))
    check("real BYE reaches S3", st["s3"].get("phase_name") == "ended" and any("partner_left" in x for x in dev["s3"].lines), st)
    for name in dev:
        send(name, ":coop stop")
        send(name, ":home")
    pump(2)
    for name in dev:
        send(name, ":coop open")
    st = wait_all(phase_is("countdown", "playing"), 15)
    check("remembered partners reconnect automatically", st is not None, st)
    check("reconnect session matches", st["s3"].get("session") == st["c6"].get("session"), st)
    for name in dev:
        send(name, ":coop stop")
        send(name, ":home")
    pump(4)
    send("c6", ":net")
    check("C6 original Wi-Fi restored",
          any("[NET] state connected" in x and "ap off" in x for x in dev["c6"].lines[-15:]), dev["c6"].lines[-10:])
    check("no autoplay and no duo clear claimed",
          all(not any(re.match(r"^\[COOP\] autoplay on\b", x) or re.match(r"^\[COOP\] result .*record=duo\b", x) for x in d.lines)
              for d in dev.values()))
    check("no restart or panic",
          all(not any("Guru Meditation" in x or x.startswith("rst:") or x.startswith("[BOOT] reset") for x in d.lines) for d in dev.values()))
finally:
    (root / "results.json").write_text(json.dumps(res, indent=2) + "\n")
    try:
        for name in dev:
            send(name, "u")
            send(name, ":coop stop")
            send(name, ":home")
            send(name, "m")
    finally:
        for d in dev.values():
            d.s.close()
            d.log.close()
