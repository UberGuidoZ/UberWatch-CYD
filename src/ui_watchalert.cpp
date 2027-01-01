// SquachWatch-CYD — watched-target alert screen implementation
#include "plain_words.h"
#include "ui_watchalert.h"
#include "theme.h"
#include "privacy.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

// Shared by the drawing and the hit test so the two cannot drift -- the rule
// every other panel here follows. Full width minus a margin: it is the only
// control on the screen, so there is nothing for it to crowd.
static const int REMOVE_H = 26;
static void removeRect(TFT_eSPI& t, int& x, int& y, int& w, int& h) {
    const int margin = 10;
    w = t.width() - 2 * margin;
    if (w > 240) w = 240;
    h = REMOVE_H;
    x = (t.width() - w) / 2;
    y = t.height() - h - margin;
    if (Theme::compact()) { h = 20; y = t.height() - h - 4; }
}

// The full label needs ~22 characters and the narrowest portrait rotation
// cannot hold it. Shortened rather than shrunk: size-1 is already the
// smallest the built-in font offers.
static const char* removeLabel(TFT_eSPI& t, int w) {
    const char* full = "REMOVE FROM WATCH LIST";
    // At the size this button will actually be drawn. On a wide panel that is
    // size 2, where the full label wants 270 px in a 240 px box -- so it takes
    // the short word and keeps the bigger letters, rather than keeping all
    // twenty-two characters and being the one small button on the screen.
    t.setTextSize(Theme::uiTextSize(t, 1));
    const bool fits = t.textWidth(full) <= w - 8;
    t.setTextSize(1);
    return fits ? full : "UNWATCH";
}

// A radar scope that has found the thing you told it to look for. The radar's
// distance is the signal, not a direction: the blip's angle is fixed per target,
// its radius is how strong it is, and its last few positions draw the approach.
// Beside it, a line every few seconds, round and round until it is tapped.
static uint8_t  s_lineStep = 0;
static uint32_t s_lineAt   = 0;
static bool     s_lineFirst = true;
static char     s_line[96];
static const uint32_t LINE_MS = 7000;
static WatchList::Event s_event = WatchList::Event::BACK;
static uint32_t s_away = 0;
static bool     s_locked = false;
void uiWatchAlertSetEvent(WatchList::Event e, uint32_t away, bool locked) { s_event = e; s_away = away; s_locked = locked; }
static const char* headWord() { return s_event == WatchList::Event::LEFT ? "IT LEFT" : s_event == WatchList::Event::CLOSER ? "CLOSER" : "LOCKED ON"; }

namespace {

struct WatchView {
    const char*   label;
    DetectionType type;       // UNKNOWN when the log has no row for it
    bool          haveRssi;
    int8_t        rssi;
    float         f;          // signal as 0..1, -100 dBm to -30 dBm
    int8_t        trend;      // +1 closer, -1 further, 0 holding
};

WatchView gather(const DetectionEngine& eng) {
    WatchView v{};
    v.label = eng.watchLabel();
    v.type  = DetectionType::UNKNOWN;
    for (uint8_t i = 0; i < eng.logCount(); i++) {
        const Detection* d = eng.logAt(i);
        const int foc = eng.watchFocus();
        if (d && foc >= 0 && WatchList::mac((uint8_t)foc) && memcmp(d->mac, WatchList::mac((uint8_t)foc), 6) == 0 &&
            (d->channel == 0) == WatchList::ble((uint8_t)foc)) {
            v.type = d->type;
            if (!v.label || !v.label[0]) v.label = d->name;
            break;
        }
    }
    // Kept from another day: the log has no row for it, the list knows.
    if (v.type == DetectionType::UNKNOWN && eng.watchFocus() >= 0) v.type = WatchList::type((uint8_t)eng.watchFocus());
    if (!v.label || !v.label[0]) v.label = "UNKNOWN DEVICE";
    // Every line this screen draws goes through v.label.
    static char pv[40];
    v.label = Privacy::name(v.label, pv, sizeof pv);
    const uint8_t n = eng.watchRssiCount();
    if (n > 0) {
        v.haveRssi = true;
        v.rssi = eng.watchRssiAt(n - 1);
        int r = v.rssi; if (r < -100) r = -100; if (r > -30) r = -30;
        v.f = (float)(r + 100) / 70.0f;
        // Two of these make one of the four-second readings the rule wants.
        int8_t s[Steady::N]; uint8_t k = 0;
        for (; k < Steady::N && 2 * k + 2 <= n; k++) {
            const int8_t a = eng.watchRssiAt((uint8_t)(n - 1 - 2 * k)), b = eng.watchRssiAt((uint8_t)(n - 2 - 2 * k));
            s[k] = a > b ? a : b;
        }
        v.trend = Steady::moving(s, k);
    }
    return v;
}

// The label, cut to fit w at the given size with a trailing "..".
void fitPrint(TFT_eSPI& t, int x, int y, const char* s, int w, uint8_t size, uint16_t col, bool centre) {
    char buf[28];
    snprintf(buf, sizeof buf, "%s", s);
    t.setTextSize(size);
    while (strlen(buf) > 3 && t.textWidth(buf) > w) {
        const size_t n = strlen(buf);
        buf[n - 3] = '.'; buf[n - 2] = '.'; buf[n - 1] = 0;
    }
    t.setTextColor(col);
    const int tw = t.textWidth(buf);
    t.setCursor(centre ? x + (w - tw) / 2 : x, y);
    t.print(buf);
}

// Ten blocks, cold on the left and hot on the right: how close, at a glance.
void trendLine(TFT_eSPI& t, int x, int y, const WatchView& v, uint16_t col, bool centreIn, int w) {
    char buf[32];
    const char* word = v.trend > 0 ? "CLOSER" : v.trend < 0 ? "FARTHER" : "STEADY";
    snprintf(buf, sizeof buf, "%d dBm  %s", (int)v.rssi, word);
    t.setTextSize(1);
    t.setTextColor(col);
    const int tw = t.textWidth(buf) + 10;
    const int x0 = centreIn ? x + (w - tw) / 2 : x;
    t.setCursor(x0 + 10, y);
    t.print(buf);
    const uint16_t ac = v.trend > 0 ? Theme::RED : col;
    if (v.trend > 0)      t.fillTriangle(x0, y + 7, x0 + 6, y + 7, x0 + 3, y, ac);
    else if (v.trend < 0) t.fillTriangle(x0, y, x0 + 6, y, x0 + 3, y + 7, ac);
    else                  t.fillRect(x0, y + 3, 7, 2, ac);
}


int historyF(const DetectionEngine& eng, float* out, int maxN) {
    const uint8_t n = eng.watchRssiCount();
    const int from = n > maxN ? n - maxN : 0;
    int k = 0;
    for (int i = from; i < n; i++) {
        int r = eng.watchRssiAt((uint8_t)i); if (r < -100) r = -100; if (r > -30) r = -30;
        out[k++] = (float)(r + 100) / 70.0f;
    }
    return k;
}

float labelAngle(const char* label) {
    uint32_t hs = 2166136261u;
    for (const char* p = label; *p; p++) { hs ^= (uint8_t)*p; hs *= 16777619u; }
    return (float)(hs % 628) / 100.0f;
}

// The text column every variant shares: headline, name, type, trend, line.
void scope(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, const WatchView& v,
           int rcx, int rcy, int R, bool tag) {
    const uint16_t g1 = 0x3800, g2 = 0x7800, g3 = Theme::RED;
    const float TAU = 6.2831853f;
    t.fillCircle(rcx, rcy, R, 0x1000);
    const float a = (float)(now % 2400) / 2400.0f * TAU;
    for (int k = 5; k >= 1; k--) {
        const float a0 = a - (float)k * 0.09f, a1 = a - (float)(k - 1) * 0.09f;
        t.fillTriangle(rcx, rcy, rcx + (int)(cosf(a0) * R), rcy + (int)(sinf(a0) * R),
                       rcx + (int)(cosf(a1) * R), rcy + (int)(sinf(a1) * R), k <= 1 ? g2 : g1);
    }
    for (int k = 1; k <= 3; k++) t.drawCircle(rcx, rcy, R * k / 3, g2);
    t.drawCircle(rcx, rcy, R + 1, g3);
    t.drawFastHLine(rcx - R, rcy, 2 * R, g1);
    t.drawFastVLine(rcx, rcy - R, 2 * R, g1);
    t.drawLine(rcx, rcy, rcx + (int)(cosf(a) * R), rcy + (int)(sinf(a) * R), g3);

    const float b = labelAngle(v.label);
    auto radius = [&](float f) { return (float)R * (0.12f + 0.78f * (1.0f - f)); };
    // The approach: where it was on each of the last few readings.
    float hf[8];
    const int hn = historyF(eng, hf, 8);
    for (int i = 0; i + 1 < hn; i++) {
        const float rr = radius(hf[i]);
        t.fillCircle(rcx + (int)(cosf(b) * rr), rcy + (int)(sinf(b) * rr), i >= hn - 3 ? 2 : 1, g2);
    }
    const float rr = radius(v.haveRssi ? v.f : 0.3f);
    const int bx = rcx + (int)(cosf(b) * rr), by = rcy + (int)(sinf(b) * rr);
    float since = a - b; while (since < 0) since += TAU;
    const float fl = since < 1.2f ? 1.0f - since / 1.2f : 0.0f;
    t.fillCircle(bx, by, 3 + (int)(fl * 3.0f), Theme::blend(g2, Theme::WHITE, (uint16_t)(fl * 255.0f)));
    const int s = 10 + (int)(3.0f * sinf((float)(now % 800) / 800.0f * TAU));
    const uint16_t lc = ((now / 250) & 1u) ? Theme::WHITE : Theme::RED;
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sy = -1; sy <= 1; sy += 2) {
            const int cx = bx + sx * s, cy = by + sy * s;
            t.drawFastHLine(sx < 0 ? cx : cx - 4, cy, 5, lc);
            t.drawFastVLine(cx, sy < 0 ? cy : cy - 4, 5, lc);
        }
    // A tag on a leader line: what it is, pinned to where it is.
    if (tag && v.type != DetectionType::UNKNOWN) {
        const char* nm = Plain::shortName(v.type);
        t.setTextSize(1);
        const int lw = t.textWidth(nm) + 6;
        const int dir = (cosf(b) > 0) ? -1 : 1;              // point the tag back toward the middle
        const int lx = bx + dir * (s + 10), ly = by - s - 10;
        t.drawLine(bx + dir * s, by - s, lx, ly + 5, lc);
        const int rx = dir > 0 ? lx : lx - lw;
        t.fillRect(rx, ly, lw, 11, Theme::BLACK);
        t.drawRect(rx, ly, lw, 11, g3);
        t.setTextColor(g3);
        t.setCursor(rx + 3, ly + 2);
        t.print(nm);
    }
}

// The scope on the left; beside it what happened, what it is, how strong and
// which way, and one line about it.
void drawScreen(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, int hintY) {
    const int w = t.width(), h = t.height();
    const WatchView v = gather(eng);
    t.fillRect(0, 0, w, h, Theme::BG);
    t.setTextFont(1);
    t.setTextWrap(false);
    char num[16];
    if (v.haveRssi) snprintf(num, sizeof num, "%d dBm", (int)v.rssi); else snprintf(num, sizeof num, "NO SIGNAL");
    if (Theme::compact()) {
        const int R = (h - 36) / 2, rcx = 6 + R, rcy = 4 + R, x0 = rcx + R + 8, cw = w - x0 - 4;
        scope(t, now, eng, v, rcx, rcy, R, false);
        fitPrint(t, x0, 6, headWord(), cw, 2, Theme::RED, false);
        fitPrint(t, x0, 28, v.label, cw, 1, Theme::CYAN, false);
        if (v.haveRssi) trendLine(t, x0, 40, v, Theme::CYAN, false, cw);
        t.setTextColor(Theme::VAPOR_PINK);
        char rows[5][48];
        const uint8_t n = Theme::wrapText(t, s_line, cw, rows, 5);
        for (uint8_t i = 0; i < n; i++) { t.setCursor(x0, 56 + i * 10); t.print(rows[i]); }
        return;
    }
    // Side by side with room for it, the scope over the words otherwise.
    const bool wide = w >= 300 && w > h, big = Theme::large();
    const int top = 26, room = hintY - 6 - top, z = big ? 3 : 2;
    int R = wide ? room / 2 - 2 : (room * 52 / 100) / 2;
    const int maxR = wide ? w * 24 / 100 : w * 40 / 100;
    if (R > maxR) R = maxR;
    const int rcx = wide ? 10 + R : w / 2, rcy = wide ? top + room / 2 : top + R;
    scope(t, now, eng, v, rcx, rcy, R, true);
    const int x0 = wide ? rcx + R + 14 : 10, cw = w - x0 - 8;
    int y = wide ? top + 4 : rcy + R + 10;
    fitPrint(t, x0, y, headWord(), cw, (uint8_t)z, Theme::RED, false);      y += 8 * z + 6;
    fitPrint(t, x0, y, v.label, cw, (uint8_t)(big ? 2 : 1), Theme::CYAN, false); y += big ? 22 : 13;
    fitPrint(t, x0, y, num, cw, (uint8_t)z, Theme::WHITE, false);
    const char* word = v.trend > 0 ? "CLOSER" : v.trend < 0 ? "FARTHER" : "STEADY";
    if (v.haveRssi) {
        t.setTextSize((uint8_t)(big ? 2 : 1));
        t.setTextColor(v.trend > 0 ? Theme::RED : Theme::VAPOR_PINK);
        t.setCursor(x0 + (int)strlen(num) * 6 * z + 8, y + (big ? 6 : 6));
        if (t.getCursorX() + t.textWidth(word) <= w - 4) t.print(word);
    }
    y += 8 * z + 8;
    Theme::bodyFontOn(t);
    t.setTextColor(Theme::VAPOR_PINK);
    char rows[6][48];
    const int lh = t.fontHeight() + 2;
    int most = (hintY - 4 - y) / lh; if (most > 6) most = 6;
    const uint8_t n = most > 0 ? Theme::wrapText(t, s_line, cw, rows, (uint8_t)most) : 0;
    for (uint8_t i = 0; i < n; i++) { t.setCursor(x0, y + i * lh); t.print(rows[i]); }
    Theme::bodyFontOff(t);
}

}  // namespace

void uiWatchAlertInit(TFT_eSPI& t) {
    t.fillRect(0, 0, t.width(), t.height(), Theme::BLACK);
    s_lineStep = 0;
    s_lineFirst = true;
}

void uiWatchAlertTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool advance) {
    const int w = t.width(), h = t.height();
    // Two ways out doing different things: anywhere on the screen dismisses
    // the alert and leaves the watch running, the button ends the watch.
    // The hint sits clear of the button by the font height plus a gap: the
    // body font's, 16 rows on the large panels.
    const int hintY = h - REMOVE_H - 10 - (Theme::large() ? 16 : 8) - 6;
    // The next line, on the pass that advances (see advance).
    if (advance && (s_lineFirst || now - s_lineAt >= LINE_MS)) {
        const WatchView v = gather(eng);
        switch (s_lineStep) {
            case 0:
                if (s_event == WatchList::Event::LEFT)
                    snprintf(s_line, sizeof s_line, "%s is gone. Nothing heard for two minutes.", v.label);
                else if (s_event == WatchList::Event::CLOSER)
                    snprintf(s_line, sizeof s_line, "%s just moved a lot closer to you.", v.label);
                else if (s_away >= 7200)
                    snprintf(s_line, sizeof s_line, "%s is back. Gone %lu %s.", v.label,
                             (unsigned long)(s_away >= 172800 ? s_away / 86400 : s_away / 3600), s_away >= 172800 ? "days" : "hours");
                else
                    snprintf(s_line, sizeof s_line, "%s is back in range.", v.label);
                break;
            case 1:
                snprintf(s_line, sizeof s_line, "%s",
                         s_event == WatchList::Event::LEFT ? "The dot is the last place it was heard."
                       : v.trend > 0 ? "It's getting closer. The nearer the middle, the nearer to you."
                       : v.trend < 0 ? "It's moving away. The dot drifts out as it goes."
                                     : "It's holding still. The nearer the middle, the nearer to you.");
                break;
            default:
#if defined(SQW_SMALL)
                snprintf(s_line, sizeof s_line, "BACK closes this. The button stops watching it.");
#else
                snprintf(s_line, sizeof s_line, s_locked ? "Tap anywhere to close this." : "Tap anywhere to close this. The button stops watching it.");
#endif
                break;
        }
        s_lineStep = (uint8_t)((s_lineStep + 1) % 3);
        s_lineAt = now;
        s_lineFirst = false;
    }
    drawScreen(t, now, eng, hintY);
    if (Theme::compact()) {
        int bx, by, bw, bh;
        removeRect(t, bx, by, bw, bh);
        if (!s_locked) Theme::drawButton(t, bx, by, bw, bh, removeLabel(t, bw), false, 1);
        return;
    }
#if defined(SQW_SMALL)
    const char* tapMsg = "BACK to dismiss";
#else
    const char* tapMsg = "tap anywhere to dismiss";
#endif
    Theme::bodyFontOn(t);
    t.setTextColor(Theme::WHITE);
    t.setCursor((w - t.textWidth(tapMsg)) / 2, hintY);
    t.print(tapMsg);
    Theme::bodyFontOff(t);
    if (s_locked) return;
    int bx, by, bw, bh;
    removeRect(t, bx, by, bw, bh);
    Theme::drawButton(t, bx, by, bw, bh, removeLabel(t, bw), false);
}

bool uiWatchAlertHitRemove(TFT_eSPI& t, int x, int y) {
    int bx, by, bw, bh;
    removeRect(t, bx, by, bw, bh);
    return x >= bx && x <= bx + bw && y >= by && y <= by + bh;
}
