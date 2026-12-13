// S3 power key and latch (board-specific; the C6 PWR has no GPIO). Policy is
// hal/pwr_key_s3.h; this file owns GPIO2/GPIO5 and the visible feedback.
// Loop task only. Nothing here blocks: serial, Wi-Fi, keys and LEDs keep running.
#pragma once

#include <stdint.h>

namespace sys {

void powerBegin();        // right after GPIO2 is driven HIGH in setup()
bool powerBootHeld();     // PWR was down at power-on and is not yet released
void powerLoop(uint32_t now);
void powerInject(int level);  // serial test hook: 1 down, 0 up, -1 back to the real key
void powerPrintStatus();

}  // namespace sys
