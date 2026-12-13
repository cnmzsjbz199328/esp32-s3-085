// S3 implementation of the C6 hal/display.h interface: GC9107 (Arduino_GFX
// Arduino_GC9107) instead of the C6's ST7735, same canvas/flush/backlight/
// screenshot behaviour so the reused UI code draws unchanged.
// Adapted from C6 Desk/DeskOS/src/hal/display.cpp. Unverified on hardware.
#include "display.h"

#include <SPI.h>

#include "board.h"

namespace hal {

namespace {
// The S3's SD card is on SDIO, so this SPI bus belongs to the LCD alone.
Arduino_DataBus *s_bus = new Arduino_HWSPI(DESK_LCD_DC, DESK_LCD_CS, DESK_LCD_SCLK, DESK_LCD_MOSI, GFX_NOT_DEFINED, &SPI,
                                           true);
// The reset pin is driven here (see displayBegin), not by the library.
Arduino_GFX *s_lcd = new Arduino_GC9107(s_bus, GFX_NOT_DEFINED, 0, DESK_LCD_IPS, DESK_LCD_W, DESK_LCD_H, DESK_LCD_COL_OFS,
                                        DESK_LCD_ROW_OFS, DESK_LCD_COL_OFS, DESK_LCD_ROW_OFS);
Arduino_Canvas *s_canvas = nullptr;
Arduino_GFX *s_target = nullptr;
bool s_pwm = false;
int s_bl = 100;
uint32_t s_flush_us = 0;
constexpr uint32_t kBlFreq = 5000;
constexpr uint8_t kBlBits = 10;
}  // namespace

bool displayBegin() {
    pinMode(DESK_LCD_CS, OUTPUT);
    digitalWrite(DESK_LCD_CS, HIGH);
    // Hardware reset with a 10 ms pulse (the panel needs microseconds) and the
    // 120 ms settle before commands. The library's own sequence adds a 100 ms
    // idle and a 120 ms pulse: 210 ms more before the first boot frame.
    pinMode(DESK_LCD_RST, OUTPUT);
    digitalWrite(DESK_LCD_RST, LOW);
    delay(10);
    digitalWrite(DESK_LCD_RST, HIGH);
    delay(120);
    const bool ok = s_lcd->begin(DESK_LCD_SPI_HZ);
    if (!ok) Serial.println("[BOOT] LCD begin failed");
    s_lcd->fillScreen(0);
    s_pwm = ledcAttach(DESK_LCD_BL, kBlFreq, kBlBits);
    if (!s_pwm) {
        pinMode(DESK_LCD_BL, OUTPUT);
        digitalWrite(DESK_LCD_BL, HIGH);
    }
    // Dark until the caller has drawn the first frame and applies the saved
    // brightness (no full-brightness black flash at boot).
    backlight(0);
    s_canvas = new Arduino_Canvas(DESK_LCD_W, DESK_LCD_H, s_lcd);
    if (s_canvas && s_canvas->begin(GFX_SKIP_OUTPUT_BEGIN)) {
        s_target = s_canvas;
    } else {
        delete s_canvas;
        s_canvas = nullptr;
        s_target = s_lcd;
        Serial.println("[BOOT] canvas allocation failed, drawing directly");
    }
    return ok;
}

Arduino_GFX *gfx() { return s_target; }
bool hasCanvas() { return s_canvas != nullptr; }

void displaySleep(bool asleep) {
    if (asleep) s_lcd->displayOff();
    else s_lcd->displayOn();
}

void flush() {
    if (!s_canvas) return;
    const uint32_t t0 = micros();
    s_canvas->flush();
    s_flush_us = micros() - t0;
}

uint32_t lastFlushUs() { return s_flush_us; }

void backlight(int percent) {
    percent = constrain(percent, 0, 100);
    s_bl = percent;
    if (!s_pwm) {
        digitalWrite(DESK_LCD_BL, percent > 0 ? HIGH : LOW);
        return;
    }
    ledcWrite(DESK_LCD_BL, (uint32_t)percent * ((1u << kBlBits) - 1) / 100);
}

int backlightPercent() { return s_bl; }

void screenshot(Print &out) {
    if (!s_canvas) {
        out.println("[SHOT] unavailable (no canvas)");
        return;
    }
    out.printf("[SHOT] %d %d RGB565LE %d\n", DESK_LCD_W, DESK_LCD_H, DESK_LCD_W * DESK_LCD_H * 2);
    out.write((const uint8_t *)s_canvas->getFramebuffer(), DESK_LCD_W * DESK_LCD_H * 2);
    out.print("\n[SHOT] END\n");
}

}  // namespace hal
