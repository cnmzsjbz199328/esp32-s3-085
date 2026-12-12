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
}
