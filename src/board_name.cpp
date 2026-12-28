// UberWatch -- see board_name.h.
#include "board_name.h"
#include <Arduino.h>
#include <Preferences.h>
#include <esp_system.h>
#if defined(ESP32) && __has_include(<esp_mac.h>)
#include <esp_mac.h>
#endif
#include <string.h>

namespace BoardName {
namespace {
// The store SquachWatch keeps its name in, so a board that is flashed from one
// to the other keeps what its owner typed.
Preferences s_prefs;
bool     s_loaded = false;
char     s_custom[MAX + 1] = "";
char     s_auto[MAX + 1] = "";
uint32_t s_boots = 0;
void load() {
    if (s_loaded) return;
    s_loaded = true;
    s_prefs.begin("squachy", false);
    s_boots = s_prefs.getUInt("boots", 0);
    s_prefs.getString("cname", s_custom, sizeof s_custom);
    uint8_t mac[6] = { 0 };
#if defined(ESP32)
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
#endif
    snprintf(s_auto, sizeof s_auto, "UBER-%02X%02X", mac[4], mac[5]);
}
}  // namespace

const char* get()    { load(); return s_custom[0] ? s_custom : s_auto; }
const char* custom() { load(); return s_custom[0] ? s_custom : nullptr; }
void set(const char* n) {
    load();
    uint8_t len = 0;
    if (n) while (len < MAX && n[len]) { s_custom[len] = n[len]; len++; }
    s_custom[len] = '\0';
    // putString() with an empty value writes nothing, and the old name would be
    // back after a restart: the key goes instead.
    if (len) s_prefs.putString("cname", s_custom);
    else     s_prefs.remove("cname");
}
const char* stockName(uint8_t idx) {
    static const char* const N[] = { "SENTRY", "SCOUT", "RAVEN", "HAWK", "SHADOW",
                                     "TRACKER", "GHOST", "RELAY", "CIPHER", "NOMAD" };
    return N[idx % (sizeof N / sizeof N[0])];
}
uint32_t boots() { load(); return s_boots; }
void noteBoot()  { load(); s_prefs.putUInt("boots", ++s_boots); }
}  // namespace BoardName
