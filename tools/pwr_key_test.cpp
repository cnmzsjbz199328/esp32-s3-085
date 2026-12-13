// Host test for the S3 PWR key policy (firmware/StarRelayS3/src/hal/pwr_key_s3.h).
// Run by tools/host_tests.sh. Pure logic only: it cannot prove the physical
// key feel, the battery cut-off or the real time from key press to power.
#include "../firmware/StarRelayS3/src/hal/pwr_key_s3.h"

#include <initializer_list>
#include <stdio.h>
#include <stdlib.h>

using namespace s3pwr;

static int g_checks = 0, g_fail = 0;
#define CHECK(c)                                                         \
    do {                                                                 \
        ++g_checks;                                                      \
        if (!(c)) {                                                      \
            ++g_fail;                                                    \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); \
        }                                                                \
    } while (0)

// Drive the key with 5 ms samples (the loop period) and OR all actions.
struct Rig {
    Key k;
    uint32_t t;
    bool screen_off = false;
    Rig(bool held_at_boot, uint32_t t0 = 1000) : t(t0) { k.begin(held_at_boot, t0); }
    uint8_t run(bool down, uint32_t ms) {
        uint8_t acts = 0;
        for (uint32_t e = 0; e < ms; e += 5) {
            acts |= k.update(down, t, screen_off);
            t += 5;
        }
        return acts;
    }
};

static void bootHoldNeverPowersOff() {
    // Held from power-on for 0.5/2/5/10 s, the press never powers off.
    for (uint32_t hold : {500u, 2000u, 5000u, 10000u}) {
        Rig r(true);
        const uint8_t a = r.run(true, hold);
        CHECK(!(a & kPowerOff));
        CHECK(r.k.state() == State::BootHold);
        CHECK(r.k.progressQ15(r.t) == 0);
        const uint8_t rel = r.run(false, 100);
        CHECK(rel & kReleased);
        CHECK(!(rel & (kShortPress | kCancelled | kPowerOff)));
        CHECK(r.k.state() == State::Idle);
        // A new press after the real release can power off.
        const uint8_t again = r.run(true, kOffMs + 50);
        CHECK(again & kPowerOff);
    }
}

static void bootBounceIsNotARelease() {
    // A 10 ms bounce while still held is not a release; the hold stays consumed.
    Rig r(true);
    r.run(true, 300);
    r.run(false, 10);
    const uint8_t a = r.run(true, 3000);
    CHECK(!(a & (kReleased | kPowerOff)));
    CHECK(r.k.state() == State::BootHold);
}

static void shortPressAndCancel() {
    Rig r(false);
    uint8_t a = r.run(true, 150);
    a |= r.run(false, 100);
    CHECK(a & kShortPress);
    CHECK(!(a & (kPowerOff | kCancelled)));
    CHECK(r.k.state() == State::Idle);

    // Visible progress, released before the threshold: cancelled, no power-off.
    uint8_t b = r.run(true, 1200);
    CHECK(r.k.progressVisible(r.t));
    const uint16_t p = r.k.progressQ15(r.t);
    CHECK(p > 10000 && p < 32768);
    b |= r.run(false, 100);
    CHECK(b & kCancelled);
    CHECK(!(b & (kPowerOff | kShortPress)));
    CHECK(!r.k.progressVisible(r.t));

    // Progress is hidden before kHintMs.
    Rig h(false);
    h.run(true, kHintMs - 60);
    CHECK(!h.k.progressVisible(h.t));
}

static void powerOffOnceThenExternal() {
    Rig r(false);
    uint8_t a = r.run(true, kOffMs + 40);
    CHECK(a & kPowerOff);
    CHECK(r.k.state() == State::OffHold);
    CHECK(r.k.progressQ15(r.t) == 32768);
    // Keep holding (battery: the key itself powers the board): no repeat.
    a = r.run(true, 3000);
    CHECK(a == kNone);
    // Released and still alive after kExternalMs: USB power.
    a = r.run(false, kExternalMs - 20);  // measured from the raw release edge
    CHECK(!(a & kExternalPower));
    a = r.run(false, 100);
    CHECK(a & kExternalPower);
    CHECK(r.k.state() == State::Idle);
    a = r.run(false, 5000);
    CHECK(a == kNone);
}

static void repressWhileReleasingIsConsumed() {
    Rig r(false);
    r.run(true, kOffMs + 40);
    r.run(false, 200);
    CHECK(r.k.state() == State::OffReleased);
    uint8_t a = r.run(true, 5000);  // pressed again: still alive, so external power
    CHECK(a & kExternalPower);
    CHECK(!(a & kPowerOff));
    CHECK(r.k.state() == State::WakeHold);
    a = r.run(false, 100);
    CHECK(a & kReleased);
}

static void screenOffPressOnlyWakes() {
    // Short or long press on a dark screen wakes and is consumed to release.
    for (uint32_t hold : {80u, 2500u, 6000u}) {
        Rig r(false);
        r.screen_off = true;
        uint8_t a = r.run(true, 40);
        CHECK(a & kWake);
        r.screen_off = false;  // the glue lit the screen
        a = r.run(true, hold);
        CHECK(!(a & (kPowerOff | kShortPress | kCancelled)));
        CHECK(!r.k.progressVisible(r.t));
        a = r.run(false, 100);
        CHECK(a & kReleased);
        CHECK(!(a & kShortPress));
        // The next press is a normal press.
        a = r.run(true, 100);
        a |= r.run(false, 100);
        CHECK(a & kShortPress);
    }
}

static void bounceAndRapidClicks() {
    Rig r(false);
    // Contact bounce shorter than the debounce: nothing at all.
    uint8_t a = 0;
    for (int i = 0; i < 6; ++i) {
        a |= r.run(true, 10);
        a |= r.run(false, 10);
    }
    a |= r.run(false, 100);
    CHECK(a == kNone);
    // Five quick clicks: five short presses, never a power-off.
    int shorts = 0;
    for (int i = 0; i < 5; ++i) {
        uint8_t x = r.run(true, 80);
        x |= r.run(false, 80);
        shorts += (x & kShortPress) ? 1 : 0;
        CHECK(!(x & kPowerOff));
    }
    CHECK(shorts == 5);
    // Release just before the threshold, debounce still pending: no power-off.
    Rig e(false);
    a = e.run(true, kOffMs - 10);
    a |= e.run(false, 60);
    CHECK(!(a & kPowerOff));
    CHECK(a & kCancelled);
}

static void millisWrap() {
    Rig r(false, 0xFFFFFF00u);
    uint8_t a = r.run(true, kOffMs + 40);  // crosses 2^32
    CHECK(a & kPowerOff);
    Rig b(true, 0xFFFFFFF0u);
    a = b.run(true, 4000);
    CHECK(!(a & kPowerOff));
    a = b.run(false, 100);
    CHECK(a & kReleased);
    Rig c(false, 0xFFFFFF80u);
    a = c.run(true, 150);
    a |= c.run(false, 100);
    CHECK(a & kShortPress);
}

int main() {
    bootHoldNeverPowersOff();
    bootBounceIsNotARelease();
    shortPressAndCancel();
    powerOffOnceThenExternal();
    repressWhileReleasingIsConsumed();
    screenOffPressOnlyWakes();
    bounceAndRapidClicks();
    millisWrap();
    printf("pwr_key_s3: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
