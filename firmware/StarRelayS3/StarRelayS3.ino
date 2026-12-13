// Star Relay S3: the co-op game on the Waveshare ESP32-S3-LCD-0.85.
// Reuses the C6 DeskOS code unchanged (shared core, HAL for keys/LEDs, co-op
// service and screen; see src/C6_SNAPSHOT.txt); S3-specific files are the board
// layer (src/hal/board.h, display_s3.cpp), a trimmed UI (src/ui/ui_s3.cpp,
// home_s3.cpp) and radio/NVS shims (src/sys/*_s3.cpp). Plan: docs/00_PLAN.md.
//
// Serial console (same letters/commands as the C6, so the C6 test tools work):
//   a/b click, A/B long, d/u = A down/up, D/U = B down/up, s screenshot,
//   m memory, h help, :home, :led, :ledfx ..., :coop ..., :crx ...,
//   :lcdcal (four-edge colour pattern), :keys (raw key levels), :info,
//   :power-status, :pwr down|up|real (PWR test hook, not a physical press)
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <esp_mac.h>
#include <esp_rtc_time.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "src/core/coop/coop_config.h"
#include "src/core/coop/coop_session.h"
#include "src/hal/board.h"
#include "src/hal/buttons.h"
#include "src/hal/display.h"
#include "src/hal/leds.h"
#include "src/sys/coop_link.h"
#include "src/sys/settings.h"
#include "src/sys/net.h"
#include "src/sys/platform_s3.h"
#include "src/sys/power_s3.h"
#include "src/sys/web.h"
#include "src/ui/home_s3.h"
#include "src/ui/screens.h"
#include "src/ui/ui.h"

const char *sys::kFirmwareVersion = "0.2.0";

namespace {
char s_line[640];  // ":crx" carries up to 250 packet bytes as hex
size_t s_line_len = 0;
bool s_in_line = false;

// Milliseconds since the chip reset (RTC timer), so boot times include ROM,
// bootloader and PSRAM start-up that millis() does not see.
uint32_t sinceResetMs() { return (uint32_t)(esp_rtc_get_time_us() / 1000); }

// Boot timeline, kept for ":power-status": a power-on by USB plug or PWR on
// battery happens before any host listens, so the boot log itself is lost.
struct BootTimes { int reset; uint32_t latch, led, lcd, home; bool held; } s_boot = {};

void printBootTimes() {
    // The RTC counts from power-on; a USB/JTAG chip reset does not clear it, so
    // absolute values are only "since power" after a power-on reset.
    const bool rtc_valid = s_boot.reset == ESP_RST_POWERON;
    Serial.printf("[BOOT] reset=%d rtc_since_power_valid=%d latch=%u ms; after latch: first LED +%u ms, "
                  "first screen +%u ms, home +%u ms; PWR held at boot=%d\n",
                  s_boot.reset, rtc_valid, (unsigned)s_boot.latch, (unsigned)(s_boot.led - s_boot.latch),
                  (unsigned)(s_boot.lcd - s_boot.latch), (unsigned)(s_boot.home - s_boot.latch), (int)s_boot.held);
}

bool fromHex(const char *h, uint8_t *out, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        unsigned v = 0;
        if (sscanf(h + 2 * i, "%2x", &v) != 1) return false;
        out[i] = (uint8_t)v;
    }
    return strlen(h) == 2 * n;
}

void printMem(const char *tag) {
    Serial.printf("[MEM] %s free=%u max_alloc=%u min_free=%u psram_free=%u loop_stack_free=%u\n", tag,
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                  (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
                  (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM), (unsigned)uxTaskGetStackHighWaterMark(nullptr));
}

void info() {
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    Serial.printf("[INFO] %s rev %u, %u cores, flash %u B, psram %u B, sta %02x:%02x:%02x:%02x:%02x:%02x\n",
                  ESP.getChipModel(), (unsigned)ESP.getChipRevision(), (unsigned)ESP.getChipCores(),
                  (unsigned)ESP.getFlashChipSize(), (unsigned)ESP.getPsramSize(), mac[0], mac[1], mac[2], mac[3],
                  mac[4], mac[5]);
    Serial.printf("[INFO] fw %s, co-op protocol %u.%u, config v%u/%08x\n", sys::kFirmwareVersion, coop::kProtoMajor,
                  coop::kProtoMinor, coop::kConfigVersion, (unsigned)coop::configHash());
}

void help() {
    Serial.println(
        "[help] keys: a/b click, A/B long, d/u = A down/up, D/U = B down/up; s screenshot, m memory, h help\n"
        "[help] :home  :info  :keys  :lcdcal  :led  :ledfx <marker N|progress P|flash ok|flash bad|off>\n"
        "[help] :power-status  :power-test  :pwr down|up|real (test hook)  :settings [field value]\n"
        "[help] :coop open|practice|radio|serial|stop|status|invite <mac12>|accept|decline|level|swap|ready|autoplay on|off\n"
        "[help] :crx <mac12> <hex>  (co-op USB test link)");
}

// Four-edge pattern: each edge's outer 4 px are red, green, blue, yellow from the
// outside in; the outermost visible colour tells how many pixels are cut off
// (red = none, green = 1, blue = 2, yellow = 3). Any key returns.
class CalScreen : public ui::Screen {
public:
    const char *name() const override { return "lcdcal"; }
    void event(const ui::Event &e) override {
        if (e.ev == ui::Ev::Click || e.ev == ui::Ev::Long) ui::pop();
    }
    void render(Arduino_GFX *g, uint32_t) override {
        g->fillScreen(0x0000);
        const uint16_t c[4] = {0xF800, 0x07E0, 0x001F, 0xFFE0};
        for (int i = 0; i < 4; ++i) g->drawRect(i, i, 128 - 2 * i, 128 - 2 * i, c[i]);
        ui::textCenter(g, "LCD CAL", 44, 0xFFFF);
        ui::textCenter(g, "outer edge red", 58, 0xFFFF);
        ui::textCenter(g, "= no offset error", 70, 0xFFFF);
    }
};

void lcdCalibration() {
    ui::push(new CalScreen());
    Serial.println("[LCD] calibration pattern (red outermost on every edge = offsets right); any key returns");
}

void coopCommand(char *arg) {
    char *rest = strchr(arg, ' ');
    if (rest) *rest++ = 0;
    const uint32_t now = millis();
    coop::Session &s = sys::coopSession();
    const int start = !strcmp(arg, "open") ? 0 : !strcmp(arg, "practice") ? 1 : !strcmp(arg, "radio") ? 2
                      : !strcmp(arg, "serial") ? 3 : -1;
    if (start >= 0) {
        ui::home();
        ui::push(ui::makeCoop(start));
    } else if (!strcmp(arg, "stop")) {
        sys::coopStop("serial :coop stop");
    } else if (!strcmp(arg, "status")) {
        sys::coopStatus();
        const auto &lobby = s.hostState();
        Serial.printf("[S3LOBBY] level=%u swap=%u first=%u input_delay_ms=%u\n",
                      lobby.level, lobby.swap, lobby.first, (unsigned)s.inputDelayMs());
    } else if (!strcmp(arg, "invite") && rest) {
        coop::Mac m;
        Serial.printf("[COOP] invite %s\n", strlen(rest) == 12 && fromHex(rest, m.b, 6) && s.invite(m, now) ? "sent" : "refused");
    } else if (!strcmp(arg, "journey")) {
        ui::home();ui::push(ui::makeCoop(4));
    } else if (!strcmp(arg, "autoplay") && rest) {
        sys::coopAutoplay(!strcmp(rest, "on"));
    } else if (!strcmp(arg, "level")) {
        s.lobbyLevel(now);
    } else if (!strcmp(arg, "swap")) {
        s.lobbySwap(now);
    } else if (!strcmp(arg, "ready")) {
        s.lobbyReady(now);
    } else if (!strcmp(arg, "accept") || !strcmp(arg, "decline")) {
        s.answerInvite(!strcmp(arg, "accept"), now);
    } else {
        Serial.println("[COOP] usage: :coop open|practice|radio|serial|stop|status|invite <mac12>|accept|decline|level|swap|ready|autoplay on|off");
    }
    sys::coopUserInput(now);
    ui::dirty();
}

void lineCommand(char *cmd) {
    char *arg = strchr(cmd, ' ');
    if (arg) *arg++ = 0;
    if (!strcmp(cmd,"settings")) {
        if(!arg) {
            auto st=sys::settingsGet();
            Serial.printf("[SETTINGS] brightness=%u led=%u off_s=%u\n",st.brightness,st.led_max,st.dim_after_s);
        } else {
            char field[24];int value;auto st=sys::settingsGet();bool valid=false;
            if(sscanf(arg,"%23s %d",field,&value)==2) {
                if(!strcmp(field,"brightness")&&value>=5&&value<=100){st.brightness=value;valid=true;}
                if(!strcmp(field,"led")&&value>=0&&value<=255){st.led_max=value;valid=true;}
                if(!strcmp(field,"off_s")&&value>=0&&value<=3600){st.dim_after_s=value;valid=true;}
            }
            const bool ok=valid&&sys::settingsPut(st);
            Serial.printf("[SETTINGS] %s\n",ok?"saved":"refused");if(ok){ui::applySettings();ui::wake();}
        }
    } else if (!strcmp(cmd,"power-status")) {ui::powerStatus();sys::powerPrintStatus();printBootTimes();
    } else if (!strcmp(cmd,"pwr") && arg) {
        if (!strcmp(arg,"down")) sys::powerInject(1);
        else if (!strcmp(arg,"up")) sys::powerInject(0);
        else if (!strcmp(arg,"real")) sys::powerInject(-1);
        else Serial.println("[POWER] usage: :pwr down|up|real");
    } else if (!strcmp(cmd,"power-test")) {ui::powerTest(arg && !strcmp(arg,"sleep"));
    } else if (!strcmp(cmd,"reboot")) {sys::coopStop("serial reboot");Serial.flush();ESP.restart();
    } else if (!strcmp(cmd,"wifi")) {
        if(arg&&!strcmp(arg,"setup"))sys::netRequestAp();
        else if(arg&&!strcmp(arg,"close"))sys::netCloseConfig();
        else if(arg&&!strcmp(arg,"off"))sys::netRequestOff();
        else if(arg&&!strcmp(arg,"reconnect"))sys::netResume();
        else if(arg&&!strncmp(arg,"connect ",8)) {
            char *pass=strchr(arg+8,'|');
            if(pass){*pass++=0;sys::netRequestConnect(arg+8,pass);memset(pass,0,strlen(pass));}
            else Serial.println("[NET] use connect SSID|password (never logged)");
        }
        const auto n=sys::netStatus();
        Serial.printf("[NETSTATUS] state=%s ap=%d lent=%d online=%d ip=%s error=%s\n",sys::netStateName(n.state),n.ap_on,n.lent,sys::netOnline(),n.ip,n.last_error);
        ui::wake();
    } else if (!strcmp(cmd, "home")) {
        ui::home();
    } else if (!strcmp(cmd, "info")) {
        info();
    } else if (!strcmp(cmd, "keys")) {
        Serial.printf("[KEYS] KEY(A)=%d BOOT(B)=%d PWR=%d (1 = pressed)\n", hal::buttonRawHeld(hal::KEY_A),
                      hal::buttonRawHeld(hal::KEY_B), digitalRead(S3_BTN_PWR) == LOW);
    } else if (!strcmp(cmd, "lcdcal")) {
        lcdCalibration();
    } else if (!strcmp(cmd, "led")) {
        auto r = hal::ledsRead();
        const char *names[] = {"app", "system", "feedback", "alert"};
        Serial.printf("[LED] top=%s fx=%s out=", r.top < 0 ? "none" : names[r.top], desk::fxName(r.fx));
        for (int i = 0; i < 8; ++i) Serial.printf("%s%02X%02X%02X", i ? " " : "", r.out[i].r, r.out[i].g, r.out[i].b);
        Serial.printf("\n[LED] show_us last=%u max=%u count=%u\n", r.last_us, r.max_us, r.count);
    } else if (!strcmp(cmd, "ledfx") && arg) {
        desk::FxSpec s{desk::Fx::Off, desk::kLedSelect, desk::kLvlFocus, 0, 0, 1000, 1, millis()};
        int n = 0;
        bool valid = true;
        if (!strcmp(arg, "off")) hal::ledDebugStop();
        else {
            if (sscanf(arg, "marker %d", &n) == 1 && n >= 0 && n < 8) s.fx = desk::Fx::Marker, s.slot = (uint8_t)n;
            else if (sscanf(arg, "progress %d", &n) == 1 && n >= 0 && n <= 100) s.fx = desk::Fx::Progress, s.frac_q15 = (uint16_t)(n * 32768 / 100);
            else if (!strcmp(arg, "flash ok") || !strcmp(arg, "flash bad")) {
                s.fx = desk::Fx::Flash;
                s.level = desk::kLvlMax;
                s.color = !strcmp(arg, "flash ok") ? desk::kLedOk : desk::kLedBad;
            } else valid = false;
            if (valid) hal::ledDebug(s);
        }
        Serial.printf("[LED] debug fx=%s\n", valid ? desk::fxName(s.fx) : "invalid");
    } else if (!strcmp(cmd, "coop") && arg) {
        coopCommand(arg);
    } else if (!strcmp(cmd, "crx") && arg) {
        char *hx = strchr(arg, ' ');
        if (hx) *hx++ = 0;
        uint8_t mac[6], pkt[250];
        const size_t n = hx ? strlen(hx) / 2 : 0;
        if (strlen(arg) == 12 && fromHex(arg, mac, 6) && hx && n <= sizeof(pkt) && fromHex(hx, pkt, n))
            sys::coopInject(mac, pkt, n);
        else if (hx && n > sizeof(pkt) && strlen(arg) == 12 && fromHex(arg, mac, 6))
            sys::coopInject(mac, pkt, sizeof(pkt) + 1);  // counted as too long, never copied
        else
            Serial.println("[COOP] :crx rejected (expects <mac12> <hex>)");
    } else {
        Serial.printf("[help] unknown command ':%s'\n", cmd);
    }
}

void console() {
    while (Serial.available()) {
        const int c = Serial.read();
        if (s_in_line) {
            if (c == '\n' || c == '\r') {
                s_line[s_line_len] = 0;
                s_in_line = false;
                lineCommand(s_line);
            } else if (s_line_len < sizeof(s_line) - 1) {
                s_line[s_line_len++] = (char)c;
            }
            continue;
        }
        switch (c) {
            case ':': s_in_line = true, s_line_len = 0; break;
            case 'a': ui::injectKey('a', 'c'); break;
            case 'b': ui::injectKey('b', 'c'); break;
            case 'A': ui::injectKey('a', 'l'); break;
            case 'B': ui::injectKey('b', 'l'); break;
            case 'd': ui::injectKey('a', 'd'); break;
            case 'u': ui::injectKey('a', 'u'); break;
            case 'D': ui::injectKey('b', 'd'); break;
            case 'U': ui::injectKey('b', 'u'); break;
            case 's':
                Serial.setTxTimeoutMs(250);
                hal::screenshot(Serial);
                Serial.flush();
                Serial.setTxTimeoutMs(0);
                break;
            case 'm': printMem("now"); break;
            case 'h': case '?': help(); break;
            default: break;
        }
    }
}

}  // namespace

void setup() {
    // First statement: hold the power latch, or battery power drops when PWR is released.
    // From here on the user may release PWR; everything visible below means it is safe.
    pinMode(S3_PWR_LATCH, OUTPUT);
    digitalWrite(S3_PWR_LATCH, HIGH);
    const uint32_t r_latch = sinceResetMs();
    const uint32_t app_us = (uint32_t)esp_timer_get_time();
    sys::powerBegin();  // samples PWR: a press held since power-on is consumed until release
    pinMode(S3_CHARGE_STAT, INPUT_PULLUP);
    Serial.setTxBufferSize(4096);
    Serial.begin(115200);
    Serial.setTxTimeoutMs(0);
    const uint32_t t0 = millis();
    // Saved settings first (NVS read, a few ms) so the first light respects them.
    sys::settingsBegin();
    const sys::Settings st = sys::settingsGet();
    hal::ledsBegin();
    hal::ledsMax(st.led_max);
    hal::ledFx(hal::LED_FEEDBACK, {desk::Fx::Progress, desk::kLedSelect, desk::kLvlDim, 0, 32768, 0, 0, 0});
    hal::ledsShow(millis());
    const uint32_t r_led = sinceResetMs();
    hal::displayBegin();
    Arduino_GFX *g = hal::gfx();
    g->fillScreen(ui::col::BG);
    ui::textCenter(g, "STAR RELAY", 44, ui::col::ACCENT, 1);
    ui::textCenter(g, sys::kFirmwareVersion, 58, ui::col::MUTED);
    ui::textCenter(g, "STARTING...", 80, ui::col::TEXT);
    if (sys::powerBootHeld()) ui::textCenter(g, "RELEASE PWR", 100, ui::col::ACCENT);
    hal::flush();
    hal::backlight(st.brightness);
    const uint32_t r_lcd = sinceResetMs();
    hal::buttonsBegin();
    sys::netBegin(false);
    ui::begin();
    ui::push(ui::makeHomeS3());
    hal::ledBootDone(millis());
    Serial.printf("\n[BOOT] Star Relay S3 %s, reset %d\n", sys::kFirmwareVersion, (int)esp_reset_reason());
    info();
    printMem("ready");
    s_boot = {(int)esp_reset_reason(), r_latch, r_led, r_lcd, sinceResetMs(), sys::powerBootHeld()};
    Serial.printf("[BOOT] ready in %lu ms (app start-up %u ms before setup)\n", (unsigned long)(millis() - t0),
                  (unsigned)(app_us / 1000));
    printBootTimes();
    help();
}

void loop() {
    const uint32_t now = millis();
    console();
    sys::netLoop(millis());
    ui::loop(millis());
    // After ui::loop, as on the C6: queued key edges reach the co-op session first.
    if (sys::coopLoop(millis())) ui::dirty();
    sys::powerLoop(millis());
    hal::ledsShow(millis());
    vTaskDelay(pdMS_TO_TICKS(5));
}
