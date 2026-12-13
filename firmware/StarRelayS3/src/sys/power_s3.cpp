// S3 PWR key glue: debounced policy from hal/pwr_key_s3.h, latch on GPIO2,
// screen/LED feedback through ui (sys/platform_s3.h). See docs/12 and docs/13.
//
// Persistence: every NVS write on the S3 (settings, Wi-Fi credentials, partner)
// runs synchronously in the loop task, and so does this file, so power-off
// never starts in the middle of a write. Busy states (co-op, Wi-Fi setup) do
// not block the key: co-op is stopped (BYE to the partner) first.
#include "power_s3.h"

#include <Arduino.h>

#include "../hal/board.h"
#include "../hal/leds.h"
#include "../hal/pwr_key_s3.h"
#include "../ui/ui.h"
#include "coop_link.h"
#include "platform_s3.h"

namespace sys {

namespace {
s3pwr::Key s_key;
int s_inject = -1;
bool s_boot_held = false, s_led_progress = false, s_latch = true;
uint32_t s_notice_until = 0, s_off_at = 0;

bool rawDown() { return s_inject >= 0 ? s_inject == 1 : digitalRead(S3_BTN_PWR) == LOW; }

void latch(bool on) {
    digitalWrite(S3_PWR_LATCH, on ? HIGH : LOW);
    s_latch = on;
}

const char *stateName(s3pwr::State s) {
    switch (s) {
        case s3pwr::State::BootHold: return "boot_hold";
        case s3pwr::State::Idle: return "idle";
        case s3pwr::State::WakeHold: return "wake_hold";
        case s3pwr::State::Pressed: return "pressed";
        case s3pwr::State::OffHold: return "off_hold";
        case s3pwr::State::OffReleased: return "off_released";
    }
    return "?";
}
}  // namespace

void powerBegin() {
    pinMode(S3_BTN_PWR, INPUT_PULLUP);
    delayMicroseconds(100);  // let the pull-up settle before the first read
    s_boot_held = digitalRead(S3_BTN_PWR) == LOW;
    s_key.begin(s_boot_held, millis());
}

bool powerBootHeld() { return s_key.state() == s3pwr::State::BootHold; }

void powerInject(int level) {
    s_inject = level < 0 ? -1 : level ? 1 : 0;
    Serial.printf("[POWER] PWR %s (serial test hook, not a physical press)\n",
                  s_inject < 0 ? "back to the real key" : s_inject ? "injected down" : "injected up");
}

void powerPrintStatus() {
    Serial.printf("[POWER] pwr=%s raw=%d latch=%d boot_held=%d injected=%d usb_host=%d\n", stateName(s_key.state()),
                  rawDown(), s_latch, s_boot_held, s_inject >= 0, (int)HWCDC::isPlugged());
}

void powerLoop(uint32_t now) {
    using namespace s3pwr;
    const uint8_t a = s_key.update(rawDown(), now, ui::dimmed());
    if (a & kWake) {
        ui::wake();
        Serial.println("[POWER] PWR: screen on; this press is consumed until release");
    }
    if (a & kReleased) Serial.println("[POWER] PWR released (consumed press ended)");
    if (a & kShortPress) {
        ui::toast("HOLD PWR 2s = OFF", 2200);
        Serial.println("[POWER] PWR short press: hint shown");
    }
    if (a & kCancelled) {
        ui::toast("POWER OFF CANCELLED", 1800);
        Serial.println("[POWER] PWR released before 2 s: power-off cancelled");
    }
    if (a & kPowerOff) {
        s_off_at = now;
        sys::coopStop("power off");
        ui::wake();
        hal::ledsDim(0, 1);
        ui::powerView(ui::PowerView::Release);
        Serial.println("[POWER] PWR held 2 s: co-op stopped, LEDs off, latch released; waiting for release");
        latch(false);
    }
    if (a & kExternalPower) {
        latch(true);
        hal::ledsDim(1, 1);
        s_notice_until = now + 3500;
        ui::powerView(ui::PowerView::ExternalPower);
        ui::wake();
        Serial.printf("[POWER] still running %u ms after release with the latch off: external (USB) power; "
                      "latch held again (power-off requested %u ms ago)\n",
                      (unsigned)kExternalMs, (unsigned)(now - s_off_at));
    }

    const State st = s_key.state();
    if (s_key.down() && !ui::dimmed()) ui::wake();  // no auto screen-off while PWR is down
    const bool progress = s_key.progressVisible(now);
    if (progress) {
        hal::ledFx(hal::LED_FEEDBACK, {desk::Fx::Progress, desk::kLedBad, desk::kLvlMax, 0, s_key.progressQ15(now), 0, 0, 0});
        s_led_progress = true;
    } else if (s_led_progress) {
        hal::ledFx(hal::LED_FEEDBACK, {desk::Fx::Off, {}, 0, 0, 0, 0, 0, 0});
        s_led_progress = false;
    }
    if (st == State::OffHold || st == State::OffReleased) ui::powerView(ui::PowerView::Release);
    else if ((int32_t)(s_notice_until - now) > 0) ui::powerView(ui::PowerView::ExternalPower);
    else if (progress) ui::powerView(ui::PowerView::Hold, s_key.progressQ15(now));
    else if (st == State::BootHold) ui::powerView(ui::PowerView::ReleaseBanner);
    else ui::powerView(ui::PowerView::None);
}

}  // namespace sys
