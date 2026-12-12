// S3 implementation of the radio-loan part of the C6 sys/net.h, the only part
// the reused sys/coop_link.cpp calls. This firmware has no station network,
// SoftAP or mDNS: the radio is off until the co-op screen borrows it, and off
// again when it is returned. (C6: Desk/DeskOS/src/sys/net.cpp netAcquireRadio.)
#include "net.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>

namespace sys {

namespace {
bool s_lent = false;
}

bool netAcquireRadio(uint8_t channel, char *err, size_t cap) {
    if (s_lent) {
        snprintf(err, cap, "radio already in use");
        return false;
    }
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);  // no modem sleep: ESP-NOW latency matters more than power here
    WiFi.disconnect(false, false);
    const esp_err_t e = esp_wifi_set_channel(channel, WIFI_SECOND_CHAN_NONE);
    if (e != ESP_OK) {
        WiFi.mode(WIFI_OFF);
        snprintf(err, cap, "channel %u refused: %s", channel, esp_err_to_name(e));
        return false;
    }
    wifi_country_t cc = {};
    esp_wifi_get_country(&cc);
    s_lent = true;
    Serial.printf("[NET] radio on for co-op: channel %u, country %.2s (%u-%u)\n", channel, cc.cc, cc.schan,
                  cc.schan + cc.nchan - 1);
    return true;
}

void netReleaseRadio() {
    if (!s_lent) return;
    s_lent = false;
    WiFi.mode(WIFI_OFF);
    Serial.println("[NET] radio off");
}

bool netRadioLent() { return s_lent; }

}  // namespace sys
