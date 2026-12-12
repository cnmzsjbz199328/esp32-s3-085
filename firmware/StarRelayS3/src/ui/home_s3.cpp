// S3 root screen: the only way in is CO-OP (the reused C6 co-op screen).
// System-screen keys as on the C6: A click = open, B long = back (nothing to
// go back to from here).
#include "home_s3.h"

#include <Arduino.h>
#include <esp_mac.h>

#include "../core/coop/coop_session.h"
#include "../hal/board.h"
#include "screens.h"

namespace ui {

namespace {
class HomeS3 : public Screen {
public:
    const char *name() const override { return "home"; }
    uint32_t refreshMs() const override { return 1000; }
    int ledSlot() const override { return 0; }
    void event(const Event &e) override {
        if (e.key == Key::A && e.ev == Ev::Click) push(makeCoop());
    }
    void render(Arduino_GFX *g, uint32_t) override {
        g->fillScreen(col::BG);
        textCenter(g, "STAR RELAY", 22, col::ACCENT, 1);
        textCenter(g, "S3 0.85", 34, col::MUTED);
        coop::Mac m;
        esp_read_mac(m.b, ESP_MAC_WIFI_STA);
        char code[5], line[24];
        coop::macCode(m, code);
        snprintf(line, sizeof(line), "YOU %s", code);
        textCenter(g, line, 50, col::TEXT);
        const int raw = analogRead(S3_BAT_ADC);
        const bool charging = digitalRead(S3_CHARGE_STAT) == LOW;
        snprintf(line, sizeof(line), "bat raw %d%s", raw, charging ? " CHG" : "");
        textCenter(g, line, 64, col::MUTED);
        g->fillRoundRect(24, 80, 80, 18, 4, col::LINE);
        g->drawRoundRect(24, 80, 80, 18, 4, col::ACCENT);
        textCenter(g, "CO-OP", 85, col::TEXT);
        drawFooter(g, "A OPEN");
    }
};
}  // namespace

Screen *makeHomeS3() { return new HomeS3(); }

}  // namespace ui
