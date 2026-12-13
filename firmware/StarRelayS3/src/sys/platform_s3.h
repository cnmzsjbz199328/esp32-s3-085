#pragma once
#include <stdint.h>
namespace sys {
bool netConfigActive();
bool netConfigBusy();
void netCloseConfig();
void netRequestOff();
}
namespace ui {
void screenOffS3();
// Power feedback drawn by ui_s3.cpp for sys/power_s3.cpp.
//   ReleaseBanner  bottom banner while the power-on press is still held
//   Hold           top card with the power-off progress (q15) and "release = cancel"
//   Release        full screen: power-off requested, release PWR
//   ExternalPower  full screen: still running on USB power
enum class PowerView : uint8_t { None, ReleaseBanner, Hold, Release, ExternalPower };
void powerView(PowerView v, uint16_t q15 = 0);
}
