// Waveshare ESP32-S3-LCD-0.85 wiring for Star Relay S3.
// Same macro names as the C6 DeskOS board.h, so the C6 hal/buttons.cpp and
// hal/leds.cpp are reused unchanged; only the values differ.
// Values: esp32_test repo (github.com/cnmzsjbz199328/esp32_test, commit
// 9cb86e9, boards/lcd_085/bsp_pins.h). Explanation: docs/01_BOARD_FACTS.md.
//
// Tags: [T-OK] bench-verified in esp32_test (not yet on this project's unit)
//       [REF]  official example / library default, unverified
//       [SAME] assumed identical to the C6 board (user expectation), unverified
//       [TBD]  unknown
#pragma once

// LCD: GC9107 128x128 on SPI2, write-only (no MISO).
#define DESK_LCD_MOSI 39  // [T-OK]
#define DESK_LCD_SCLK 38  // [T-OK]
#define DESK_LCD_DC 45    // [T-OK]
#define DESK_LCD_RST 40   // [T-OK]
#define DESK_LCD_CS 21    // [T-OK]
#define DESK_LCD_BL 46    // [T-OK] active HIGH
#define DESK_LCD_W 128
#define DESK_LCD_H 128
#define DESK_LCD_SPI_HZ 40000000  // [T-OK]
// Arduino_GC9107 (MADCTL 0xC8 at rotation 0) counts the panel window from the
// far end of the 132x160 GRAM: library/official offsets 2/1 [REF]. (LovyanGFX
// uses 0/32 for the same panel [T-OK].) Check with ":lcdcal" on day one.
#define DESK_LCD_COL_OFS 2  // [REF]
#define DESK_LCD_ROW_OFS 1  // [REF]
// No INVON: esp32_test found the GC9107 init table already has normal polarity
// (an extra INVON inverted every colour). Arduino_GFX ips=false sends INVOFF.
#define DESK_LCD_IPS false  // [TBD] likely; flip if colours come out inverted

// WS2812B x 8.
#define DESK_LED_PIN 48     // [T-OK] (C6: 14)
#define DESK_LED_COUNT 8    // [T-OK]
#define DESK_LED_ORDER GRB  // [T-OK] measured by esp32_test (the C6 ring is RGB)
// UI slot k (0 = 12 o'clock, clockwise) -> LED index. Same physical ring as the
// C6 is assumed (LED 0 at 9 o'clock, clockwise): [SAME], check with ":ledfx marker N".
#define DESK_LED_FOR_SLOT(k) (((k) + 2) % 8)

// Keys, active LOW with pull-ups. Vendor docs swap KEY/PWR; these are measured.
// "PLUS" is the C6 name of the action key: on this board it is KEY (GPIO4).
#define DESK_BTN_PLUS 4  // [T-OK] KEY = "A"
#define DESK_BTN_BOOT 0  // [T-OK] BOOT = "B"; strapping pin: never a boot-time gesture

// S3-only.
#define S3_BTN_PWR 5           // [T-OK] also the hardware power-on key; long press = power off
#define S3_PWR_LATCH 2         // [T-OK] drive HIGH first thing in setup(), else battery power drops
#define S3_BAT_ADC 1           // [T-OK] ADC1_CH0, x3.0 divider
#define S3_BAT_ADC_RATIO 3.0f  // [T-OK]
#define S3_CHARGE_STAT 3       // [T-OK] input pull-up, LOW = charging
