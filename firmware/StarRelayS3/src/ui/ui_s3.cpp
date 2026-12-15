// S3 implementation of the C6 ui/ui.h interface, trimmed to what Star Relay S3
// needs: screen stack, key gestures and routing (system screens and rawKeys()
// game screens), B-hold progress on the LED ring, toasts, the system LED marker
// and the drawing helpers. Adapted from C6 Desk/DeskOS/src/ui/ui.cpp (same key
// semantics and thresholds); no Lua apps, timer, store, pairing or idle power.
#include "ui.h"

#include <Arduino.h>
#include <string.h>

#include "../core/gesture.h"
#include "../hal/buttons.h"
#include "../hal/display.h"
#include "../hal/leds.h"
#include "../sys/settings.h"
#include "../sys/coop_link.h"
#include "../sys/platform_s3.h"
#include "screens.h"

namespace ui {

namespace {
constexpr int kStackMax = 8;
constexpr uint32_t kSysLongMs = 600;
constexpr uint32_t kGameExitMs = 1000;  // B hold on rawKeys() screens (C6: kAppExitMs)
constexpr uint32_t kClickMaxMs = 600;

Screen *s_stack[kStackMax];
int s_depth = 0;
bool s_dirty = true;
uint32_t s_last_render = 0;
desk::Gesture s_g[2];
char s_toast[48] = {};
uint32_t s_toast_until = 0;
bool s_hold_progress = false;
uint8_t s_led_max = 80, s_brightness = 80;
bool s_off=false, s_swallow_wake[2]={false,false};
uint32_t s_activity=0;
// A USB host keeps a lit screen on, as on common dev boards: no automatic screen
// off while one is attached. Only a computer is visible (SOF frames); a bare
// charger is not. HWCDC::isPlugged() follows SOF and can flap for a few ms, so a
// host counts for 3 s after its last frame. Losing it restarts the idle clock.
// Its return does not light a dark screen: a sleeping Mac resumes USB for its
// maintenance wakes about every 15 min, which kept the screen lit most of the
// night (2026-12-15). A key lights it. A screen-off picked in the menu holds.
uint32_t s_usb_seen=0;
bool s_usb_host=false;
bool usbHostAttached(uint32_t now) {
    if (HWCDC::isPlugged()) s_usb_seen = now | 1;
    return s_usb_seen && (int32_t)(now - s_usb_seen) < 3000;
}
uint32_t s_release_at[2] = {0, 0};  // injected long presses
PowerView s_power = PowerView::None;
uint16_t s_power_q15 = 0;

void updateSystemLeds();

void deliver(Key k, Ev e, uint32_t t) {
    Screen *s = top();
    if (!s) return;
    if (k == Key::B && e == Ev::Long && s_depth > 1) {
        s_hold_progress = false;
        hal::ledFx(hal::LED_FEEDBACK, {desk::Fx::Off, {}, 0, 0, 0, 0, 0, 0});
        hal::ledFlash(hal::LED_FEEDBACK, {desk::Fx::Flash, desk::kLedAccent, desk::kLvlMax, 0, 0, 0, 1, millis()});
    }
    s->event(Event{k, e, t});
    updateSystemLeds();  // the marker follows the selection, not only screen changes
    s_dirty = true;
}

void routeRaw(uint8_t key, uint8_t ev, uint32_t t) {
    if (key == hal::KEY_A) {
        if (ev & desk::Gesture::DOWN) deliver(Key::A, Ev::Down, t);
        if (ev & desk::Gesture::UP) deliver(Key::A, Ev::Up, t);
    } else {
        if (ev & desk::Gesture::CLICK) deliver(Key::B, Ev::Click, t);
        if (ev & desk::Gesture::LONG) deliver(Key::B, Ev::Long, t);
    }
}

void handleEdges(uint32_t now) {
    hal::BtnEdge e;
    const bool raw_top = top() && top()->rawKeys();
    while (hal::buttonsPop(&e)) {
        if (s_off && e.down) {
            wake();
            s_swallow_wake[e.key]=true;
            for(auto &g:s_g)g.swallow();
            continue;
        }
        s_activity=millis();
        if(s_swallow_wake[e.key]) {
            if(!e.down)s_swallow_wake[e.key]=false;
            continue;
        }
        if (!e.injected) hal::ledDebugStop();
        const uint32_t lim = (raw_top && e.key == hal::KEY_B) ? kGameExitMs : kSysLongMs;
        if (!e.down) {
            // A slow loop can see the release after the long threshold passed:
            // judge the long press by the release's edge time, before the release.
            const uint8_t lp = s_g[e.key].poll(e.t_ms, lim);
            if (lp) {
                Serial.printf("[key] %s long\n", e.key == hal::KEY_A ? "A" : "B");
                if (raw_top) routeRaw(e.key, lp, e.t_ms);
                else deliver(e.key == hal::KEY_A ? Key::A : Key::B, Ev::Long, e.t_ms);
                if (top() && !top()->rawKeys() && raw_top) {  // the long press left the game screen
                    s_g[e.key].onUp(e.t_ms, kClickMaxMs);
                    continue;
                }
            }
        }
        const uint8_t ev = e.down ? s_g[e.key].onDown(e.t_ms) : s_g[e.key].onUp(e.t_ms, kClickMaxMs);
        if (!ev) continue;
        if (ev & desk::Gesture::CLICK)
            Serial.printf("[key] %s click%s\n", e.key == hal::KEY_A ? "A" : "B", e.injected ? " (injected)" : "");
        if (raw_top) routeRaw(e.key, ev, e.t_ms);
        else if (ev & desk::Gesture::CLICK) deliver(e.key == hal::KEY_A ? Key::A : Key::B, Ev::Click, e.t_ms);
    }
    for (uint8_t k = 0; k < 2; ++k) {
        const uint32_t lim = (raw_top && k == hal::KEY_B) ? kGameExitMs : kSysLongMs;
        const uint8_t ev = s_g[k].poll(now, lim);
        if (!ev) continue;
        Serial.printf("[key] %s long\n", k == hal::KEY_A ? "A" : "B");
        if (raw_top) routeRaw(k, ev, now);
        else deliver(k == hal::KEY_A ? Key::A : Key::B, Ev::Long, now);
    }
}

void updateHoldLeds(uint32_t now) {
    const bool game = top() && top()->rawKeys();
    const uint32_t held = s_g[1].heldFor(now);
    if ((game || s_depth > 1) && s_g[1].held() && !s_g[1].longFired() && held >= 200) {
        const uint32_t end = game ? kGameExitMs : kSysLongMs;
        const uint32_t elapsed = held - 200;
        hal::ledFx(hal::LED_FEEDBACK, {desk::Fx::Progress, desk::kLedAccent, desk::kLvlMax, 0,
                                       (uint16_t)(elapsed >= end - 200 ? 32768 : elapsed * 32768 / (end - 200)), 0, 0, 0});
        s_hold_progress = true;
    } else if (s_hold_progress) {
        hal::ledFx(hal::LED_FEEDBACK, {desk::Fx::Off, {}, 0, 0, 0, 0, 0, 0});
        s_hold_progress = false;
    }
}

bool holdPromptOnScreen() { return s_led_max == 0 && top() && top()->rawKeys(); }

bool powerFullScreen() { return s_power == PowerView::Release || s_power == PowerView::ExternalPower; }

// Full-screen power states replace the page; they say only what is true now.
void drawPowerScreen(Arduino_GFX *g) {
    g->fillScreen(col::BG);
    if (s_power == PowerView::Release) {
        textCenter(g, "POWER OFF", 30, col::ACCENT, 2);
        textCenter(g, "RELEASE PWR", 62, col::TEXT);
        textCenter(g, "to switch off", 74, col::MUTED);
    } else {
        textCenter(g, "STILL ON", 26, col::ACCENT, 2);
        textCenter(g, "USB POWER", 56, col::TEXT);
        textCenter(g, "keeps it running.", 70, col::MUTED);
        textCenter(g, "Unplug USB, then", 88, col::MUTED);
        textCenter(g, "hold PWR 2s.", 100, col::MUTED);
    }
}

void drawPowerOverlay(Arduino_GFX *g) {
    if (s_power == PowerView::Hold) {
        g->fillRect(0, 0, 128, 34, col::CARD);
        textCenter(g, "HOLD TO POWER OFF", 3, col::TEXT);
        g->drawRect(4, 13, 120, 7, col::MUTED);
        g->fillRect(5, 14, (int)((uint32_t)s_power_q15 * 118 / 32768), 5, col::BAD);
        textCenter(g, "RELEASE = CANCEL", 24, col::MUTED);
    } else if (s_power == PowerView::ReleaseBanner) {
        g->fillRect(0, 103, 128, 25, col::CARD);
        textCenter(g, "ON - RELEASE PWR", 107, col::ACCENT);
        textCenter(g, "(hold again = off)", 118, col::MUTED);
    }
}

void drawOverlays(Arduino_GFX *g, uint32_t now) {
    if (holdPromptOnScreen() && s_g[1].held() && !s_g[1].longFired()) {  // LED-less fallback
        const uint32_t h = s_g[1].heldFor(now);
        if (h > 250) {
            const int w = (int)min<uint32_t>(128, (h - 250) * 128 / (kGameExitMs - 250));
            g->fillRect(0, 0, 128, 12, col::BG);
            g->fillRect(0, 10, w, 2, col::BAD);
            text(g, "HOLD B TO EXIT", 22, 2, col::TEXT);
        }
    }
    drawPowerOverlay(g);
    if (s_toast[0] && (int32_t)(s_toast_until - now) > 0) {
        const int w = (int)strlen(s_toast) * 6 + 8;
        const int x = (128 - w) / 2;
        g->fillRoundRect(x, 100, w, 14, 4, col::LINE);
        text(g, s_toast, x + 4, 103, col::TEXT);
    } else {
        s_toast[0] = 0;
    }
}

bool overlaysActive(uint32_t now) {
    return (s_toast[0] && (int32_t)(s_toast_until - now) > 0) || (holdPromptOnScreen() && s_g[1].held()) ||
           s_power == PowerView::Hold;
}

void updateSystemLeds() {
    Screen *s = top();
    if (!s) return;
    hal::ledActive(hal::LED_APP, false);
    hal::ledActive(hal::LED_SYSTEM, true);
    hal::ledClear(hal::LED_SYSTEM);
    desk::FxSpec fx{};
    if (s->ledFx(&fx, millis())) {
        hal::ledFx(hal::LED_SYSTEM, fx);
        return;
    }
    const int slot = s->ledSlot();
    if (slot >= 0)
        hal::ledFx(hal::LED_SYSTEM, {desk::Fx::Marker, desk::kLedSelect, desk::kLvlFocus, (uint8_t)(slot % 8), 0, 0, 0, 0});
}
}  // namespace

void begin() {
    s_activity=millis();
    applySettings();
}

void applySettings() {
    const sys::Settings st = sys::settingsGet();
    s_led_max = st.led_max;
    s_brightness = st.brightness;
    hal::backlight(s_off?0:s_brightness);
    hal::ledsMax(s_led_max);
    s_dirty = true;
}

Screen *top() { return s_depth ? s_stack[s_depth - 1] : nullptr; }

void push(Screen *s) {
    if (!s) return;
    if (s_depth == kStackMax) {  // drop the oldest non-root screen
        Screen *old = s_stack[1];
        old->leave();
        delete old;
        memmove(&s_stack[1], &s_stack[2], sizeof(Screen *) * (kStackMax - 2));
        --s_depth;
    }
    if (top()) top()->leave();
    s_stack[s_depth++] = s;
    s->enter();
    for (auto &g : s_g) g.swallow();  // a press that opened this screen must not act on it
    updateSystemLeds();
    s_dirty = true;
}

void pop() {
    if (s_depth <= 1) return;
    Screen *s = s_stack[--s_depth];
    s->leave();
    delete s;
    top()->enter();
    for (auto &g : s_g) g.swallow();
    updateSystemLeds();
    s_dirty = true;
}

void replace(Screen *s) {
    if (s_depth <= 1) {
        push(s);
        return;
    }
    Screen *old = s_stack[--s_depth];
    old->leave();
    delete old;
    s_stack[s_depth++] = s;
    s->enter();
    for (auto &g : s_g) g.swallow();
    updateSystemLeds();
    s_dirty = true;
}

void home() {
    while (s_depth > 1) pop();
}

void dirty() { s_dirty = true; }

void toast(const char *t, uint32_t ms) {
    snprintf(s_toast, sizeof(s_toast), "%.20s", t);
    s_toast_until = millis() + ms;
    s_dirty = true;
}

void showPairCode() {}  // no phone pairing on the S3
void powerView(PowerView v, uint16_t q15) {
    s_power_q15 = q15;  // progress alone redraws at the 10 Hz overlay rate
    if (v == s_power) return;
    s_power = v;
    s_dirty = true;
}
void wake() {
    s_activity=millis();
    if(s_off) {
        s_off=false;
        hal::backlight(s_brightness);
        hal::ledsDim(1,1);
        s_dirty=true;
        Serial.println("[POWER] awake (screen only)");
    }
}
bool dimmed() { return s_off; }
void screenOffS3() {
    if(sys::coopMode()!=sys::CoopMode::Off || sys::netConfigActive() || sys::netConfigBusy()) {
        toast("Busy: stays awake");return;
    }
    s_off=true;hal::backlight(0);hal::ledDebugStop();hal::ledsDim(0,1);
    Serial.println("[POWER] screen off (CPU and USB remain awake)");
}
void powerStatus() {
    Serial.printf("[POWER] off=%d backlight=%d timeout=%u idle_ms=%u screen=%s usb_keep_lit=%d\n",s_off,
                  hal::backlightPercent(),sys::settingsGet().dim_after_s,(unsigned)(millis()-s_activity),top()?top()->name():"none",
                  (int)s_usb_host);
}
void powerTest(bool sleep) {
    if(sleep){Serial.println("[POWER] light sleep is not enabled");return;}
    screenOffS3();
}

void injectKey(char key, char kind) {
    const uint8_t k = key == 'a' ? hal::KEY_A : hal::KEY_B;
    switch (kind) {
        case 'd': hal::buttonsInject(k, true); break;
        case 'u': hal::buttonsInject(k, false); break;
        case 'c':
            hal::buttonsInject(k, true);
            hal::buttonsInject(k, false);
            break;
        case 'l':  // hold past every long threshold; loop() releases it
            hal::buttonsInject(k, true);
            s_release_at[k] = millis() + 1150;
            break;
    }
}

void loop(uint32_t now) {
    for (uint8_t k = 0; k < 2; ++k)
        if (s_release_at[k] && (int32_t)(now - s_release_at[k]) >= 0) {
            s_release_at[k] = 0;
            hal::buttonsInject(k, false);
        }
    handleEdges(now);
    const auto st=sys::settingsGet();
    const bool host=usbHostAttached(now);
    if(host!=s_usb_host) {
        s_usb_host=host;
        Serial.println(host?"[POWER] USB host attached: a lit screen stays on":"[POWER] USB host gone: idle timer restarts");
    }
    if(host)s_activity=now;
    if(sys::coopMode()!=sys::CoopMode::Off || sys::netConfigActive() || sys::netConfigBusy())wake();
    else if(!s_off && st.dim_after_s && (int32_t)(now-s_activity)>=(int32_t)(st.dim_after_s*1000u))screenOffS3();
    if(s_off)return;
    updateHoldLeds(millis());
    Screen *s = top();
    if (!s) return;
    s->tick(now);
    s = top();  // tick may change the screen
    if (!s) return;
    updateSystemLeds();
    const uint32_t refresh = s->refreshMs();
    const bool periodic = refresh && now - s_last_render >= refresh;
    const bool anim = overlaysActive(now) && now - s_last_render >= 100;
    if (s_dirty || periodic || anim) {
        Arduino_GFX *g = hal::gfx();
        if (powerFullScreen()) drawPowerScreen(g);
        else {
            s->render(g, now);
            drawOverlays(g, now);
        }
        hal::flush();
        s_last_render = now;
        s_dirty = false;
    }
}

// ---------------------------------------------------------------- helpers (as in the C6 ui.cpp)

void text(Arduino_GFX *g, const char *s, int x, int y, uint16_t c, int size) {
    g->setTextWrap(false);
    g->setTextSize(size);
    g->setTextColor(c);
    g->setCursor(x, y);
    g->print(s);
}

void textCenter(Arduino_GFX *g, const char *s, int y, uint16_t c, int size) {
    text(g, s, (128 - (int)strlen(s) * 6 * size) / 2, y, c, size);
}

int textWrap(Arduino_GFX *g, const char *s, int x, int y, int cols, int max_lines, uint16_t c) {
    int lines = 0;
    char buf[32];
    while (*s && lines < max_lines) {
        while (*s == ' ') ++s;
        int n = (int)strlen(s);
        if (n > cols) {
            n = cols;
            for (int i = cols; i > cols / 2; --i)
                if (s[i] == ' ') {
                    n = i;
                    break;
                }
        }
        const int nl = (int)(strchr(s, '\n') ? strchr(s, '\n') - s : n);
        if (nl < n) n = nl;
        snprintf(buf, sizeof(buf), "%.*s", n < (int)sizeof(buf) - 1 ? n : (int)sizeof(buf) - 1, s);
        text(g, buf, x, y + lines * 10, c);
        s += n;
        if (*s == '\n') ++s;
        ++lines;
    }
    return lines;
}

void drawHeader(Arduino_GFX *g, const char *title) {
    g->fillRect(0, 0, 128, 13, col::CARD);
    text(g, title, 3, 3, col::ACCENT);
}

void drawFooter(Arduino_GFX *g, const char *hint) {
    g->fillRect(0, 117, 128, 11, col::BG);
    textCenter(g, hint, 119, col::MUTED);
}

void drawList(Arduino_GFX *g, const char *const *rows, const char *const *right, int n, int sel, int y0,
              int visible) {
    int first = sel - visible / 2;
    if (first > n - visible) first = n - visible;
    if (first < 0) first = 0;
    for (int i = 0; i < visible && first + i < n; ++i) {
        const int idx = first + i;
        const int y = y0 + i * 20;
        const bool on = idx == sel;
        g->fillRoundRect(2, y, 124, 18, 4, on ? col::LINE : col::BG);
        if (on) g->drawRoundRect(2, y, 124, 18, 4, col::ACCENT);
        text(g, rows[idx], 7, y + 5, on ? col::TEXT : col::MUTED);
        if (right && right[idx]) text(g, right[idx], 122 - (int)strlen(right[idx]) * 6, y + 5, col::MUTED);
    }
}

}  // namespace ui
