// UberWatch -- updates over WiFi. See uw_ota.h.
#include "uw_ota.h"
#if UW_OTA
#include "clock.h"
#include "ota_core.h"
#include "ota_wifi.h"
#include "serial_flush.h"
#include "settings.h"
#include "uw_ota_fmt.h"
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

namespace UwOta {
namespace {

// The update page by its own name, then by GitHub's, should the name ever lapse.
const char* const BASES[] = { "https://uberguidoz.com/UberWatch-CYD/firmware/", "https://uberguidoz.github.io/UberWatch-CYD/firmware/" };
const char* const NS = "uwota";          // go: asked for. day: last looked. ver: the newest heard of
const uint32_t PATIENCE_MS = 90000;      // this board can join and then hear nothing for a minute (ota_wifi.cpp, #85)
const uint32_t STALL_MS    = 20000;

void (*s_draw)(const View&) = nullptr;
View s_v;
bool s_ran = false;
char s_ver[24] = "";

void show(Step st, uint8_t pct = 0) { s_v.step = st; s_v.percent = pct; if (s_draw) s_draw(s_v); }
void stop(const char* why) {
    Serial.printf("[uwota] stopped: %s\n", why);
    s_v.why = why;
    show(Step::STOPPED);
}

// A TLS handshake wants 6 KB of stack or so, and setup() has 8 KB with setup()'s
// own frame already on it. The heap is nearly empty this early, so the work gets a
// task with plenty, and setup() waits for it.
bool onBigStack(void (*fn)()) {
#if defined(ESP32)
    static void (*s_fn)() = nullptr;
    static volatile bool s_done = false;
    s_fn = fn;
    s_done = false;
    if (xTaskCreatePinnedToCore([](void*) {
            s_fn();
            Serial.printf("[uwota] stack never used: %u of 16384\n", (unsigned)uxTaskGetStackHighWaterMark(nullptr));
            s_done = true;
            vTaskDelete(nullptr);
        }, "uwota", 16384, nullptr, 1, nullptr, 1) != pdPASS) return false;
    while (!s_done) delay(20);
    delay(50);                           // the idle task gives the stack back
    return true;
#else
    fn();
    return true;
#endif
}

bool line(WiFiClientSecure& c, char* out, size_t cap, uint32_t ms) {
    size_t n = 0;
    for (uint32_t t0 = millis(); millis() - t0 < ms;) {
        const int ch = c.available() > 0 ? c.read() : -1;
        if (ch < 0) { if (!c.connected()) return false; delay(2); continue; }
        if (ch == '\n') { if (n && out[n - 1] == '\r') n--; out[n] = 0; return true; }
        if (n + 1 < cap) out[n++] = (char)ch;
    }
    return false;
}

// Asks for base + file and reads the headers. 200 with a length leaves the body
// waiting in `c`. 0: no answer. Redirects are followed to https alone.
int get(WiFiClientSecure& c, const char* base, const char* file, int32_t& length) {
    char url[192], host[64], path[128], l[200];
    snprintf(url, sizeof url, "%s%s", base, file);
    for (int hop = 0; hop < 4; hop++) {
        c.stop();
        length = -1;
        if (!UwOtaFmt::split(url, host, sizeof host, path, sizeof path)) return -1;
        c.setInsecure();                 // the signature is what is checked: see uw_ota.h
        c.setHandshakeTimeout(15);
        const uint32_t t0 = millis();
        if (!c.connect(host, 443, 10000)) { Serial.printf("[uwota] %s: no connection after %lu ms (heap %lu)\n", host, (unsigned long)(millis() - t0), (unsigned long)ESP.getFreeHeap()); return 0; }
        c.printf("GET %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: UberWatch\r\nAccept-Encoding: identity\r\nConnection: close\r\n\r\n", path, host);
        if (!line(c, l, sizeof l, STALL_MS) || strncmp(l, "HTTP/", 5)) return 0;
        const char* sp = strchr(l, ' ');
        const int code = sp ? atoi(sp + 1) : 0;
        char loc[192] = "";
        bool whole = false, chunked = false;
        while (line(c, l, sizeof l, STALL_MS)) {
            if (!l[0]) { whole = true; break; }
            if (!strncasecmp(l, "Content-Length:", 15)) length = atol(l + 15);
            else if (!strncasecmp(l, "Transfer-Encoding:", 18)) chunked = true;
            else if (!strncasecmp(l, "Location:", 9)) { const char* v = l + 9; while (*v == ' ') v++; if (strlen(v) < sizeof loc) strcpy(loc, v); }
        }
        if (!whole) return 0;
        Serial.printf("[uwota] %s%s: %d, %ld bytes, %lu ms\n", host, path, code, (long)length, (unsigned long)(millis() - t0));
        if (code >= 300 && code < 400) {
            if (loc[0] == '/') { char u[192]; if (snprintf(u, sizeof u, "https://%s%s", host, loc) >= (int)sizeof u) return -1; strcpy(url, u); }
            else if (loc[0]) strcpy(url, loc);
            else return -1;
            continue;
        }
        return code == 200 && (chunked || length <= 0) ? -1 : code;
    }
    return -1;
}

// The page's note about its newest version. 200 and a note that reads, 404 when there is none.
int note(const char* base, UwOtaFmt::Note& o) {
    WiFiClientSecure c;
    char file[40];
    snprintf(file, sizeof file, "ota-%s.json", OtaCore::buildName());
    int32_t len = 0;
    const int code = get(c, base, file, len);
    if (code != 200) return code;
    char body[768];
    if (len >= (int32_t)sizeof body) return -1;
    int32_t n = 0;
    for (uint32_t t0 = millis(); n < len && millis() - t0 < STALL_MS;) {
        const int r = c.available() > 0 ? c.read((uint8_t*)body + n, (size_t)(len - n)) : 0;
        if (r > 0) n += r; else if (!c.connected()) break; else delay(2);
    }
    body[n] = 0;
    return n == len && UwOtaFmt::parseNote(body, o) ? 200 : -1;
}

void remember(const char* ver) {
    Preferences p;
    if (!p.begin(NS, false)) return;
    p.putUShort("day", (uint16_t)Clock::localDay());
    if (ver && p.getString("ver", "") != ver) p.putString("ver", ver);
    p.end();
}

// One try at the whole file. nullptr when it is installed.
const char* fetch(const char* base, const UwOtaFmt::Note& o, bool& again) {
    again = false;
    WiFiClientSecure c;
    int32_t len = 0;
    const int code = get(c, base, o.file, len);
    if (code == 0)   { again = true; return "The site did not answer"; }
    if (code != 200) return "The download is not there";
    if ((uint32_t)len != o.size) return "The download is the wrong size";
    OtaCore::peekReset();                // a try before this one may have stopped halfway
    OtaCore::Fail f = OtaCore::begin(o.size, o.sig, o.sigLen);
    if (f == OtaCore::Fail::TOO_BIG) return "It is too big for this board";
    if (f != OtaCore::Fail::NONE)    return "The board could not write it";
    uint8_t buf[2048];
    uint32_t got = 0, last = millis(), drew = 0;
    while (got < o.size) {
        const int a = c.available();
        const int r = a > 0 ? c.read(buf, (size_t)a < sizeof buf ? (size_t)a : sizeof buf) : 0;
        if (r <= 0) {
            if ((a <= 0 && !c.connected()) || millis() - last > STALL_MS) { OtaCore::abort(); again = true; return "The download stopped"; }
            delay(2);
            continue;
        }
        const size_t n = (uint32_t)r > o.size - got ? o.size - got : (size_t)r;
        if (!OtaCore::write(buf, n)) { OtaCore::abort(); return "The board could not write it"; }
        got += n;
        last = millis();
        if (last - drew > 250) { drew = last; show(Step::DOWNLOADING, (uint8_t)((uint64_t)got * 100 / o.size)); }
    }
    c.stop();
    show(Step::CHECKING, 100);
    switch (OtaCore::finish()) {
        case OtaCore::Fail::NONE:          return nullptr;
        case OtaCore::Fail::BAD_SIGNATURE: return "It is not signed by UberGuidoZ";
        case OtaCore::Fail::TOO_OLD:       return "It is older than this one";
        default:                           return "It arrived damaged";
    }
}

void job() {
    show(Step::LOOKING);
    UwOtaFmt::Note o;
    const char* base = BASES[0];
    int code = 0;
    const uint32_t t0 = millis();
    for (uint8_t i = 0; ; i++) {
        base = BASES[i % 2];
        code = note(base, o);
        if (code == 200 || millis() - t0 > PATIENCE_MS) break;
        if (code != 0 && i >= 1) break;  // both names answered, with something else
        delay(1500);
    }
    if (code == 404) { stop("No WiFi update is out yet"); return; }
    if (code == 0)   { stop("The update page did not answer"); return; }
    if (code != 200) { stop("This WiFi blocks the update page"); return; }
    snprintf(s_ver, sizeof s_ver, "%s", o.version);
    s_v.version = s_ver;
    remember(o.version);
    Serial.printf("[uwota] newest is %s, running %s\n", o.version, OtaCore::runningVersion());
    if (!UwOtaFmt::newer(o.version, OtaCore::runningVersion())) { show(Step::NEWEST); return; }
    const char* why = nullptr;
    for (int i = 0; i < 3; i++) {
        show(Step::DOWNLOADING, 0);
        bool again;
        why = fetch(base, o, again);
        if (!why) {
            show(Step::INSTALLED, 100);
            delay(2500);
            serialFlush();
            ESP.restart();
        }
        if (!again) break;
        Serial.printf("[uwota] %s: trying again\n", why);
        delay(3000);
    }
    stop(why);
}

// WiFi is up: bootCheck() calls this, and takes it down after. The radio need
// not nap while Bluetooth is not up yet, and must again before it is: the two
// together without the nap is a crash at start.
void session(bool) {
    s_ran = true;
    const wifi_ps_type_t was = WiFi.getSleep();
    WiFi.setSleep(WIFI_PS_NONE);
    if (!onBigStack(job)) stop("Not enough memory");
    WiFi.setSleep(was);
}

void daily(bool clockOk) {
    // The time server answered, so this WiFi carries something and the day is known.
    if (!clockOk || !Clock::trusted()) return;
    Preferences p;
    p.begin(NS, true);
    const uint16_t day = p.getUShort("day", 0);
    p.end();
    if (day == (uint16_t)Clock::localDay()) return;
    remember(nullptr);                   // before the try: a bad one costs a few seconds a day, not at every start
    onBigStack([] {
        UwOtaFmt::Note o;
        if (note(BASES[0], o) == 200) remember(o.version);
    });
}

}  // namespace

void request() {
    Preferences p;
    if (p.begin(NS, false)) { p.putBool("go", true); p.end(); }
}
bool takeRequest() {
    Preferences p;
    if (!p.begin(NS, false)) return false;
    const bool go = p.getBool("go", false);
    if (go) p.remove("go");              // before it starts, so nothing can make it start over and over
    p.end();
    return go;
}

void run(void (*draw)(const View&)) {
    s_draw = draw;
    s_ran = false;
    s_v = View();
    show(Step::JOINING);
    OtaWifi::setOnline(session);
    OtaWifi::bootCheck(30000);
    OtaWifi::setOnline(nullptr);
    if (!s_ran) stop("No saved WiFi here could be joined");
    delay(s_v.step == Step::STOPPED ? 6000 : 3000);
    s_draw = nullptr;
}

void arm() {
    OtaWifi::setOnline(Settings::updateLook() ? daily : nullptr);
}

const char* heardOf(char* out, size_t n) {
    Preferences p;
    out[0] = 0;
    if (p.begin(NS, true)) { snprintf(out, n, "%s", p.getString("ver", "").c_str()); p.end(); }
    return out;
}

}  // namespace UwOta
#endif
