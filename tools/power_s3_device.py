#!/usr/bin/env python3
"""S3 power-key device check (E2, USB powered). Usage: power_s3_device.py --port P OUTDIR

PWR presses here come from the ':pwr down|up' serial hook, which feeds the same
debounced policy as the GPIO but is NOT a physical press: it proves the state
machine, the non-blocking loop and the real latch/USB-power branch on this board,
not the key feel, battery cut-off or key-to-power delay. Every check is recorded;
a failure does not stop the run. OUTDIR must be new (old runs are kept).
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


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--port", required=True)
    ap.add_argument("outdir", type=Path)
    args = ap.parse_args()
    args.outdir.mkdir(parents=True, exist_ok=False)
    d = peer.Dev(args.port, str(args.outdir))
    results, timings = [], {}

    def check(name, ok, detail=""):
        results.append(dict(name=name, ok=bool(ok), detail=str(detail)[:400]))
        print(f"[{'PASS' if ok else 'FAIL'}] {name} {detail}", flush=True)

    def cmd(text, wait=0.4):
        n = len(d.lines)
        d.send(text + "\n", wait)
        return d.lines[n:]

    def power():
        lines = cmd(":power-status", 0.4)
        out = " ".join(lines)
        # Only the [POWER] lines: the [BOOT] line has its own latch= (a time).
        pw = " ".join(x for x in lines if x.startswith("[POWER]"))
        return dict(re.findall(r"(\w+)=([\w.]+)", pw)), out

    def since(pattern, start, timeout):
        return d.wait_line(pattern, timeout, start)

    try:
        # A. Reset (USB-JTAG RTS, as esptool) and read the boot timeline.
        d.pump(0.3)
        n = len(d.lines)
        d.s.rts = True
        time.sleep(0.1)
        d.s.rts = False
        line = since(r"\[BOOT\] reset=\d+ rtc_since_power_valid", n, 10)
        check("boot timeline printed", line is not None, line)
        if line:
            m = re.search(r"reset=(\d+) rtc_since_power_valid=(\d) latch=(\d+) ms; after latch: first LED \+(\d+) ms, "
                          r"first screen \+(\d+) ms, home \+(\d+) ms; PWR held at boot=(\d)", line)
            check("boot timeline parsed", m is not None, line)
            if m:
                reset, valid, latch, led, lcd, home, held = map(int, m.groups())
                timings["boot"] = dict(reset=reset, rtc_valid=valid, latch=latch, led=led, screen=lcd, home=home)
                # A USB/JTAG chip reset does not clear the RTC: absolute time only after a power-on.
                if valid:
                    check("latch within 1 s of power-on", latch < 1000, latch)
                check("first LED <= 200 ms after the latch", led <= 200, led)
                check("first screen <= 300 ms after the latch (panel needs 120+120 ms)", lcd <= 300, lcd)
                check("PWR not held at a USB reset", held == 0, line)
        d.pump(2.0)
        out = " ".join(cmd(":info", 0.5))
        check("ESP32-S3, MAC 10:51:db:39:7f:60", "ESP32-S3" in out and "10:51:db:39:7f:60" in out, out)
        check("config v3/9ed99135", "config v3/9ed99135" in out, out)
        st, raw = power()
        check("idle, latch on, USB host seen", st.get("pwr") == "idle" and st.get("latch") == "1"
              and st.get("usb_host") == "1", raw)

        # B. Short press: hint only.
        n = len(d.lines)
        d.send(":pwr down\n", 0.12)
        d.send(":pwr up\n", 0.3)
        check("short press shows the power-off hint", since(r"short press: hint shown", n, 1.5), "")
        d.pump(0.2)
        d.screenshot("short-press-hint.png")
        check("short press does not power off", not any("held 2 s" in x for x in d.lines[n:]))

        # C. Visible hold, released early: cancelled; serial answers during the hold.
        n = len(d.lines)
        d.send(":pwr down\n", 1.1)
        d.screenshot("hold-progress.png")
        t = time.monotonic()
        st, raw = power()
        timings["status_reply_during_hold_s"] = round(time.monotonic() - t, 3)
        check("serial answers while PWR is held", st.get("pwr") == "pressed", raw)
        d.send(":pwr up\n", 0.4)
        check("release before 2 s cancels", since(r"power-off cancelled", n, 1.5), "")
        check("no power-off on a cancelled hold", not any("held 2 s" in x for x in d.lines[n:]))
        st, raw = power()
        check("latch still on after cancel", st.get("latch") == "1", raw)

        # D. Full hold on USB from a co-op lobby: one power-off, USB power detected, latch back on.
        cmd(":coop practice", 0.3)
        check("practice lobby open", since(r"phase \w+ -> lobby", 0, 6) is not None)
        n = len(d.lines)
        t_down = time.monotonic()
        d.send(":pwr down\n", 0.05)
        off = since(r"PWR held 2 s", n, 4)
        timings["hold_to_poweroff_s"] = round(time.monotonic() - t_down, 3)
        check("power-off at about 2 s", off is not None and 1.9 <= timings["hold_to_poweroff_s"] <= 2.6,
              timings["hold_to_poweroff_s"])
        st, raw = power()
        check("latch released while PWR still held", st.get("latch") == "0" and st.get("pwr") == "off_hold", raw)
        check("co-op stopped on power-off", any("power off" in x for x in d.lines[n:]), "")
        d.screenshot("off-release-pwr.png")
        n2 = len(d.lines)
        d.pump(1.5)  # keep holding: nothing repeats
        check("no repeated power-off while held", not any("held 2 s" in x for x in d.lines[n2:]))
        t_up = time.monotonic()
        d.send(":pwr up\n", 0.05)
        ext = since(r"external \(USB\) power", n2, 3)
        timings["release_to_usb_detect_s"] = round(time.monotonic() - t_up, 3)
        check("USB power detected after release", ext is not None, ext)
        st, raw = power()
        check("latch on again, key idle", st.get("latch") == "1" and st.get("pwr") == "idle", raw)
        d.screenshot("usb-still-on.png")
        d.pump(4.0)
        d.screenshot("after-usb-notice.png")
        st, raw = power()
        check("page back after the notice, screen on", st.get("off") == "0" and st.get("backlight") == "80", raw)
        check("exactly one power-off for the press", sum("PWR held 2 s" in x for x in d.lines[n:]) == 1)
        cmd(":home", 0.3)

        # E. Screen off: PWR wakes; even a 3 s hold of that press never powers off.
        n = len(d.lines)
        cmd(":power-test", 0.5)
        st, raw = power()
        check("screen off (backlight 0)", st.get("off") == "1" and st.get("backlight") == "0", raw)
        d.send(":pwr down\n", 0.3)
        check("PWR press wakes the screen", since(r"screen on; this press is consumed", n, 1.5), "")
        st, raw = power()
        check("awake at saved brightness", st.get("off") == "0" and st.get("backlight") == "80", raw)
        d.pump(3.0)
        d.send(":pwr up\n", 0.4)
        check("wake press consumed to release", since(r"released \(consumed press ended\)", n, 1.5), "")
        check("wake hold never powered off or hinted",
              not any(("held 2 s" in x) or ("short press" in x) for x in d.lines[n:]))
        n = len(d.lines)
        d.send(":pwr down\n", 0.12)
        d.send(":pwr up\n", 0.3)
        check("next press is a normal press", since(r"short press: hint shown", n, 1.5), "")

        # F. KEY still wakes without acting (regression of the existing rule).
        cmd(":power-test", 0.5)
        n = len(d.lines)
        d.send("a", 0.6)
        st, raw = power()
        check("KEY wakes, home not changed", st.get("off") == "0" and st.get("screen") == "home"
              and not any("click" in x for x in d.lines[n:]), raw)

        # H. A USB host keeps the screen on: the idle clock does not run; a manual screen-off still holds.
        d.pump(2.0)
        st, raw = power()
        check("USB host holds the idle clock (screen stays on)", st.get("usb_keep_lit") == "1"
              and st.get("off") == "0" and int(st.get("idle_ms", "99999")) < 500, raw)
        cmd(":power-test", 0.5)
        d.pump(3.0)
        st, raw = power()
        check("screen-off on request holds with a USB host", st.get("off") == "1", raw)
        d.send("a", 0.6)
        st, raw = power()
        check("KEY wakes it again", st.get("off") == "0", raw)

        # G. Back to the real key.
        cmd(":pwr real", 0.3)
        st, raw = power()
        check("real key restored, idle, latch on", st.get("injected") == "0" and st.get("pwr") == "idle"
              and st.get("latch") == "1" and st.get("raw") == "0", raw)
        out = " ".join(cmd(":keys", 0.3))
        check("PWR not physically pressed", "PWR=0" in out, out)
        d.screenshot("final-home.png")
    finally:
        passed = sum(r["ok"] for r in results)
        summary = dict(passed=passed, total=len(results), timings=timings, results=results)
        (args.outdir / "results.json").write_text(json.dumps(summary, indent=1))
        print(f"RESULT {passed}/{len(results)} timings={timings}")
        d.s.close()


if __name__ == "__main__":
    main()
