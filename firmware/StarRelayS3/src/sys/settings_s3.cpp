// S3 implementation of the parts of the C6 sys/settings.h this firmware uses:
// default settings (brightness, LED ceiling) and NVS blobs (the remembered
// co-op partner, key "coop_pal"). Loop task only.
#include "settings.h"

#include <Preferences.h>

namespace sys {

namespace {
Preferences s_prefs;
bool s_open = false;
bool open() {
    if (!s_open) s_open = s_prefs.begin("s3relay", false);
    return s_open;
}
}  // namespace

Settings settingsGet() { return Settings(); }  // defaults: brightness 80 %, led_max 80

bool nvsGetBlob(const char *key, void *out, size_t len) {
    return open() && s_prefs.getBytesLength(key) == len && s_prefs.getBytes(key, out, len) == len;
}

bool nvsPutBlob(const char *key, const void *data, size_t len) { return open() && s_prefs.putBytes(key, data, len) == len; }

}  // namespace sys
