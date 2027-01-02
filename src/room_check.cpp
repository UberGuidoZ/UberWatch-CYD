// UberWatch -- ROOM CHECK's bookkeeping. See include/room_check.h.
#include "room_check.h"
#include <stdlib.h>
#include <string.h>

namespace RoomCheck {
static Item*    s_item = nullptr;
static uint8_t  s_n = 0, s_dropped = 0;
static Phase    s_phase = Phase::CLOSED;
static uint32_t s_from = 0, s_end = 0, s_tick = 0, s_wifi0 = 0, s_ble0 = 0;
static bool     s_wifiDeaf = false, s_bleDeaf = false;
static const uint32_t STALL_MS = 3000;        // a loop this late was not listening

Kind kindOf(DetectionType t) {
    const uint32_t b = typeBit(t);
    return b & CAMERA_BITS ? CAMERAS : b & MIC_BITS ? MICS : b & TRACKER_BITS ? TRACKERS : KINDS;
}

bool open() {
    if (!s_item) s_item = (Item*)malloc(CAP * sizeof(Item));
    if (!s_item) return false;
    s_n = s_dropped = 0;
    s_phase = Phase::READY;
    return true;
}
void close() {
    free(s_item); s_item = nullptr;
    s_n = s_dropped = 0;
    s_phase = Phase::CLOSED;
}
void start(uint32_t now, uint32_t wifi, uint32_t ble) {
    if (!s_item) return;
    s_n = s_dropped = 0;
    s_from = s_tick = now; s_end = now + RUN_MS;
    s_wifi0 = wifi; s_ble0 = ble;
    s_wifiDeaf = s_bleDeaf = true;
    s_phase = Phase::RUNNING;
}

void look(const Detection& d) {
    if (s_phase != Phase::RUNNING || d.restored || kindOf(d.type) == KINDS) return;
    if ((int32_t)(d.lastSeen - s_from) < 0) return;
    Item* it = nullptr;
    for (uint8_t i = 0; i < s_n && !it; i++) {
        Item& x = s_item[i];
        if (x.type == d.type && (!memcmp(x.mac, d.mac, 6) || x.firstSeen == d.firstSeen)) it = &x;
    }
    if (!it) {
        if (s_n < CAP) it = &s_item[s_n++];
        else {
            Item* low = s_item;
            for (uint8_t i = 1; i < s_n; i++) if (s_item[i].peak < low->peak) low = &s_item[i];
            if (low->peak >= d.rssi) return;
            if (s_dropped < 255) s_dropped++;
            it = low;
        }
        memset(it, 0, sizeof *it);
        it->type = d.type;
        it->peak = d.rssi;
    }
    memcpy(it->mac, d.mac, 6);
    if (d.rssi > it->peak) it->peak = d.rssi;
    it->channel = d.channel; it->owner = d.owner; it->conf = d.conf; it->firstSeen = d.firstSeen;
    if (d.vendor)  it->vendor = d.vendor;
    if (d.name[0]) { strncpy(it->name, d.name, sizeof it->name - 1); it->name[sizeof it->name - 1] = 0; }
}

void finish() {
    if (s_phase != Phase::RUNNING) return;
    for (uint8_t i = 1; i < s_n; i++) {       // strongest first
        const Item x = s_item[i]; uint8_t k = i;
        while (k && s_item[k - 1].peak < x.peak) { s_item[k] = s_item[k - 1]; k--; }
        s_item[k] = x;
    }
    s_phase = Phase::DONE;
}
void tick(uint32_t now, uint32_t wifi, uint32_t ble) {
    if (s_phase != Phase::RUNNING) return;
    if (wifi != s_wifi0) s_wifiDeaf = false;
    if (ble  != s_ble0)  s_bleDeaf  = false;
    if (now - s_tick > STALL_MS) s_end += now - s_tick;       // charge mode, say: that time is owed
    s_tick = now;
    if ((int32_t)(now - s_end) >= 0) finish();
}

Phase    phase()   { return s_phase; }
uint32_t leftMs(uint32_t now) { return s_phase != Phase::RUNNING || (int32_t)(s_end - now) < 0 ? 0 : s_end - now; }
uint8_t  count()   { return s_n; }
const Item& at(uint8_t i) { return s_item[i < s_n ? i : 0]; }
uint8_t  count(Kind k) { uint8_t n = 0; for (uint8_t i = 0; i < s_n; i++) n += kindOf(s_item[i].type) == k; return n; }
int      best(Kind k)  { int b = -127; for (uint8_t i = 0; i < s_n; i++) if (kindOf(s_item[i].type) == k && s_item[i].peak > b) b = s_item[i].peak; return b; }
uint8_t  dropped()  { return s_dropped; }
bool     wifiDeaf() { return s_wifiDeaf; }
bool     bleDeaf()  { return s_bleDeaf; }
}  // namespace RoomCheck
