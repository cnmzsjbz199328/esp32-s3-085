# C6 overnight state: undetermined

- 2026-12-13 22:33 ACDT (hands-on-r2): the C6 answered nothing to `:power-status` while the S3 on
  the same capture answered at once. The C6 port node was present (last changed 17:15).
- `pmset -g log`: the Mac entered idle sleep at 17:17:26 and only had dark wakes until the
  evening. With the Mac asleep, USB SOF stops, so `usbHostAttached()` reads false and the normal
  idle policy may put the C6 into light sleep (+600 s screen off, +2400 s light sleep).
  This is the likely cause of the silence but it is NOT proven.
- The hands-on-r2 capture ran to its 90 min limit (00:03) while the question to the user was open;
  it recorded no C6 bytes at all.
- 2026-12-14 09:47 ACDT the user reported the C6 screen "already on". This probe (09:47:38) shows
  `reset=1 rtc_since_power_valid=1 sleeps=0`, fresh `[NET] connected` and SNTP at 09:47:23, and the
  C6 port node changed at 09:47: the C6 had just been power-cycled before it could be inspected.
  Whether it was in light sleep overnight cannot be recovered from this board state.
- `:info` is not a C6 command (the probe sent it by mistake; the reply is "unknown command").
