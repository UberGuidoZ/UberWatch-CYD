// UberWatch -- the plain text work behind an update over WiFi (uw_ota.h): the
// note the update page keeps about its newest version, addresses, and which of
// two versions is newer. No Arduino here, so test/uw_ota_test.cpp can hold it.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace UwOtaFmt {

struct Note {
    char     version[24] = "";    // "v1.56.48-Uber"
    char     file[64]    = "";    // beside the note: no slashes
    uint32_t size        = 0;
    uint8_t  sig[80]     = {};    // tools/sign_firmware.py's, DER
    uint8_t  sigLen      = 0;
};

// The string after "key": in a flat JSON object that tools/make_web.py wrote.
// Plain letters only: an escape, a missing quote or one too long is a no.
inline bool text(const char* body, const char* key, char* out, size_t cap) {
    const size_t k = strlen(key);
    for (const char* p = body; (p = strchr(p, '"')); p++) {
        if (strncmp(p + 1, key, k) != 0 || p[1 + k] != '"') continue;
        p += k + 2;
        while (*p == ' ' || *p == ':') p++;
        if (*p++ != '"') return false;
        size_t n = 0;
        for (; *p && *p != '"'; p++) {
            if (*p == '\\' || *p < 0x20 || *p > 0x7E || n + 1 >= cap) return false;
            out[n++] = *p;
        }
        out[n] = 0;
        return *p == '"' && n > 0;
    }
    return false;
}
inline int hexOf(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }

inline bool parseNote(const char* body, Note& o) {
    char num[12], hex[161];
    if (!text(body, "version", o.version, sizeof o.version) || !text(body, "file", o.file, sizeof o.file) ||
        !text(body, "size", num, sizeof num) || !text(body, "sig", hex, sizeof hex)) return false;
    for (const char* p = o.file; *p; p++)                       // a name, never a way out of its folder
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '.' || *p == '-' || *p == '_')) return false;
    o.size = 0;
    for (const char* p = num; *p; p++) { if (*p < '0' || *p > '9' || o.size > 99999999u) return false; o.size = o.size * 10 + (uint32_t)(*p - '0'); }
    const size_t h = strlen(hex);
    if (h < 16 || h % 2) return false;
    o.sigLen = (uint8_t)(h / 2);
    for (size_t i = 0; i < h / 2; i++) {
        const int a = hexOf(hex[2 * i]), b = hexOf(hex[2 * i + 1]);
        if (a < 0 || b < 0) return false;
        o.sig[i] = (uint8_t)(a << 4 | b);
    }
    return o.size > 0;
}

// "https://host/path" in two. Anything but https is a no.
inline bool split(const char* url, char* host, size_t hostN, char* path, size_t pathN) {
    if (strncmp(url, "https://", 8) != 0) return false;
    url += 8;
    const size_t h = strcspn(url, "/");
    if (!h || h >= hostN || strlen(url + h) >= pathN || memchr(url, ':', h) || memchr(url, '@', h)) return false;
    memcpy(host, url, h); host[h] = 0;
    strcpy(path, url[h] ? url + h : "/");
    return true;
}

// "v1.56.47-Uber" newer than "v1.56.46-Uber"? Numbers only; false when either does not read.
inline bool newer(const char* a, const char* b) {
    uint32_t v[2][3];
    const char* s[2] = { a, b };
    for (int k = 0; k < 2; k++) {
        const char* p = s[k];
        if (*p == 'v' || *p == 'V') p++;
        for (int i = 0; i < 3; i++) {
            if (i && *p++ != '.') return false;
            if (*p < '0' || *p > '9') return false;
            v[k][i] = 0;
            while (*p >= '0' && *p <= '9') { if (v[k][i] > 99999) return false; v[k][i] = v[k][i] * 10 + (uint32_t)(*p++ - '0'); }
        }
    }
    for (int i = 0; i < 3; i++) if (v[0][i] != v[1][i]) return v[0][i] > v[1][i];
    return false;
}

}  // namespace UwOtaFmt
