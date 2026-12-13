// S3 PWR key policy (GPIO5, the board's hardware power-on key). Pure logic,
// host-tested by tools/pwr_key_test.cpp; the board glue is sys/power_s3.cpp.
//
// Rule: a press that powered the board on, or that woke the screen, never
// powers it off. It is consumed until the key is really released; only a new
// press can start the power-off hold.
//
//   screen on, press < kHintMs ............ ShortPress (show how to power off)
//   screen on, hold >= kHintMs ............ progress visible; release = Cancelled
//   screen on, hold >= kOffMs ............. PowerOff (glue releases the latch)
//   after PowerOff, released for kExternalMs and still running
//                                          ExternalPower (USB keeps the board on)
//   screen off, press ..................... Wake, consumed until release
//   held at boot .......................... consumed until release
#pragma once

#include <stdint.h>

namespace s3pwr {

constexpr uint32_t kDebounceMs = 30;
constexpr uint32_t kHintMs = 300;
constexpr uint32_t kOffMs = 2000;
constexpr uint32_t kExternalMs = 800;

enum class State : uint8_t { BootHold, Idle, WakeHold, Pressed, OffHold, OffReleased };

enum Action : uint8_t {
    kNone = 0,
    kWake = 1,
    kShortPress = 2,
    kCancelled = 4,
    kPowerOff = 8,
    kExternalPower = 16,
    kReleased = 32,  // a consumed press (boot or wake) ended
};

class Key {
public:
    void begin(bool down_at_boot, uint32_t now) {
        raw_ = stable_ = down_at_boot;
        raw_at_ = now;
        state_ = down_at_boot ? State::BootHold : State::Idle;
    }

    // Feed one raw sample (true = pressed). Returns Action bits.
    uint8_t update(bool raw_down, uint32_t now, bool screen_off) {
        if (raw_down != raw_) {
            raw_ = raw_down;
            raw_at_ = now;
        }
        uint8_t act = kNone;
        if (raw_ != stable_ && since(now, raw_at_) >= kDebounceMs) {
            stable_ = raw_;
            act |= edge(stable_, raw_at_, screen_off);
        }
        // raw_ too: a release still inside its debounce window must not power off.
        if (state_ == State::Pressed && stable_ && raw_ && since(now, down_at_) >= kOffMs) {
            state_ = State::OffHold;
            act |= kPowerOff;
        }
        if (state_ == State::OffReleased && since(now, up_at_) >= kExternalMs) {
            state_ = State::Idle;
            act |= kExternalPower;
        }
        return act;
    }

    State state() const { return state_; }
    bool down() const { return stable_; }
    // Power-off hold progress, 0..32768; only while the hold is visible.
    bool progressVisible(uint32_t now) const {
        return state_ == State::Pressed && since(now, down_at_) >= kHintMs;
    }
    uint16_t progressQ15(uint32_t now) const {
        if (state_ == State::OffHold || state_ == State::OffReleased) return 32768;
        if (!progressVisible(now)) return 0;
        const uint32_t e = since(now, down_at_) - kHintMs;
        const uint32_t span = kOffMs - kHintMs;
        return (uint16_t)(e >= span ? 32768 : e * 32768u / span);
    }

private:
    static uint32_t since(uint32_t now, uint32_t t) {
        const int32_t d = (int32_t)(now - t);
        return d < 0 ? 0 : (uint32_t)d;
    }

    uint8_t edge(bool down, uint32_t t, bool screen_off) {
        switch (state_) {
            case State::BootHold:
            case State::WakeHold:
                if (!down) {
                    state_ = State::Idle;
                    return kReleased;
                }
                return kNone;
            case State::Idle:
                if (!down) return kNone;
                if (screen_off) {
                    state_ = State::WakeHold;
                    return kWake;
                }
                state_ = State::Pressed;
                down_at_ = t;
                return kNone;
            case State::Pressed:
                if (down) return kNone;
                state_ = State::Idle;
                return since(t, down_at_) < kHintMs ? kShortPress : kCancelled;
            case State::OffHold:
                if (down) return kNone;
                state_ = State::OffReleased;
                up_at_ = t;
                return kNone;
            case State::OffReleased:
                // Pressed again and still running: external power. Consume this press.
                if (!down) return kNone;
                state_ = State::WakeHold;
                return kExternalPower;
        }
        return kNone;
    }

    State state_ = State::Idle;
    bool raw_ = false, stable_ = false;
    uint32_t raw_at_ = 0, down_at_ = 0, up_at_ = 0;
};

}  // namespace s3pwr
