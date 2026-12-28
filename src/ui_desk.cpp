// SquachWatch-CYD — desk mode. See ui_desk.h.
#include "due.h"
#include "ui_desk.h"
#include "plain_words.h"
#include "clock.h"
#include "theme.h"
#include "privacy.h"
#include <Arduino.h>
#include <stdio.h>
#include <math.h>
#if SQUACH_MESH
#include "meshtalk.h"
#include "squachmesh.h"
#include "serious.h"
#include "settings.h"
#endif

namespace {

enum class Timer : uint8_t { IDLE, FOCUS, BREAK };
Timer    s_timer   = Timer::IDLE;
uint32_t s_timerEnd = 0;      // millis() when the running block ends
uint32_t s_chimeAt  = 0;      // when the last block ended, for the light

// The small alert card. Where it sits depends on the room beside the
// clock's plate, which the tick works out and leaves here for the hit test.
Detection s_alert       = {};
uint32_t  s_alertAt     = 0;
bool      s_alertOn     = false;   // rather than testing s_alertAt, which can be 0
int       s_cardX = 0, s_cardY = 0, s_cardW = 98, s_cardH = 40;
constexpr int      CARD_W = 98, CARD_H = 40;
constexpr uint32_t CARD_MS = 9000;
constexpr uint32_t FOCUS_MS = 25u * 60u * 1000u;
constexpr uint32_t BREAK_MS =  5u * 60u * 1000u;
constexpr uint32_t CHIME_MS = 6000;

void timerRects(int screenW, int screenH, int& tx, int& ty, int& tw, int& th, int& bx, int& bw) {
    const Theme::ButtonBarGeom g = Theme::computeButtonBar(screenW, screenH);
    ty = g.y; th = g.h;
    // Two buttons out of the three slots: the timer takes the first two,
    // BACK the third, so the thing you tap most is the bigger target.
    tx = g.x[0]; tw = g.x[1] + g.w[1] - g.x[0];
    bx = g.x[2]; bw = g.w[2];
    // ...less a square on the left for the settings gear, with the same gap
    // the bar leaves between its own buttons.
    const int gap = g.x[1] - (g.x[0] + g.w[0]);
    tx += th + gap;
    tw -= th + gap;
}

// The gear's square: the bar's height, at the bar's left edge.
void gearRect(int screenW, int screenH, int& x, int& y, int& s) {
    const Theme::ButtonBarGeom g = Theme::computeButtonBar(screenW, screenH);
    x = g.x[0]; y = g.y; s = g.h;
}

// A cog: eight teeth round a ring, with a hole through the middle.
void drawGear(TFT_eSPI& t, int cx, int cy, int r, uint16_t col, uint16_t bg) {
    for (int k = 0; k < 8; k++) {
        const float a = (float)k * 0.785398f;
        const int tx = cx + (int)lroundf(cosf(a) * (float)r);
        const int ty = cy + (int)lroundf(sinf(a) * (float)r);
        t.fillRect(tx - 1, ty - 1, 3, 3, col);
    }
    t.fillCircle(cx, cy, r - 1, col);
    t.fillCircle(cx, cy, r / 3 + 1, bg);
}

void timerLabel(char* out, size_t n, uint32_t now) {
    if (s_timer == Timer::IDLE) { snprintf(out, n, "FOCUS 25"); return; }
    const uint32_t left = pending(now, s_timerEnd) ? s_timerEnd - now : 0;
    const uint32_t sec  = (left + 999) / 1000;
    snprintf(out, n, "%s %lu:%02lu", s_timer == Timer::FOCUS ? "FOCUS" : "BREAK",
             (unsigned long)(sec / 60), (unsigned long)(sec % 60));
}

}  // namespace

void uiDeskInit(TFT_eSPI& t) {
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

bool uiDeskChime(uint32_t now) { return s_chimeAt && now - s_chimeAt < CHIME_MS; }

void uiDeskAlert(const Detection& d, uint32_t now) {
    // A serious card keeps its time: an AirTag a second later does not take it.
    if (uiDeskAlertUp(now) && MustHear::rank(s_alert) > MustHear::rank(d)) return;
    s_alert = d; s_alertAt = now; s_alertOn = true; }
bool uiDeskAlertUp(uint32_t now) { return s_alertOn && now - s_alertAt < CARD_MS; }
const Detection* uiDeskAlertDetection() { return &s_alert; }
bool uiDeskAlertSerious(uint32_t now) { return uiDeskAlertUp(now) && MustHear::is(s_alert); }
void uiDeskAlertDone() { s_alertOn = false; }
static uint8_t       s_waitN = 0;
static DetectionType s_waitNext = DetectionType::UNKNOWN;
static int           s_nextX = 0, s_nextY = 0, s_nextW = 0, s_nextH = 0;
void uiDeskSetWaiting(uint8_t n, DetectionType next) { s_waitN = n; s_waitNext = next; }
bool uiDeskHitNext(int x, int y, uint32_t now) {
    return s_waitN && uiDeskAlertUp(now) && x >= s_nextX && x < s_nextX + s_nextW && y >= s_nextY - 3 && y < s_nextY + s_nextH;
}
// "NEXT: PLATE CAM", a line on top of the card: one tap and it is its turn.
static void drawWaiting(TFT_eSPI& t) {
    if (!s_waitN) { s_nextW = 0; return; }
    char b[32];
    if (s_waitN > 1) snprintf(b, sizeof b, "NEXT OF %u: %s", (unsigned)s_waitN, Plain::shortName(s_waitNext));
    else             snprintf(b, sizeof b, "NEXT: %s", Plain::shortName(s_waitNext));
    t.setTextSize(1);
    s_nextH = 18;
    s_nextW = t.textWidth(b) + 14;
    s_nextX = s_cardX + s_nextW > t.width() - 4 ? t.width() - 4 - s_nextW : s_cardX;
    s_nextY = s_cardY - s_nextH - 2;
    if (s_nextY < 18) s_nextY = s_cardY + 4;                     // the big card reaches the title row: inside it
    t.fillRoundRect(s_nextX, s_nextY, s_nextW, s_nextH, 4, Theme::BG);
    t.drawRoundRect(s_nextX, s_nextY, s_nextW, s_nextH, 4, Theme::AMBER);
    t.setTextColor(Theme::AMBER, Theme::BG);
    t.setCursor(s_nextX + 7, s_nextY + 5);
    t.print(b);
}
bool uiDeskHitAlert(int x, int y, uint32_t now) {
    return uiDeskAlertUp(now) && x >= s_cardX - 4 && x <= s_cardX + s_cardW + 4 &&
           y >= s_cardY - 4 && y <= s_cardY + s_cardH + 4;
}


// ---- the message card ------------------------------------------------------
#if SQUACH_MESH
constexpr uint32_t MSG_HOLD_MS = 20000;   // shown at least this long, and while unread
int s_msgX0 = 0, s_msgY0 = 0, s_msgX1 = 0, s_msgY1 = 0;   // the card's hit box
uint32_t s_msgSeenAt = 0;   // m.at of the message a tap dismissed, so it stays down
bool     s_msgSeen   = false;

static bool messageUp(uint32_t now) {
    const MeshTalk::Message& m = MeshTalk::inbox();
    return MeshTalk::ready() && m.have && !(s_msgSeen && m.at == s_msgSeenAt) &&
           (m.unread || (uint32_t)(now - m.at) < MSG_HOLD_MS);
}

// A message from the squad: who, when and what it says, over the foot of the
// clock. A tap reads it.
static void drawMessage(TFT_eSPI& t, int bottom, uint32_t now) {
    if (!messageUp(now)) { s_msgX1 = s_msgY1 = 0; return; }
    const MeshTalk::Message& m = MeshTalk::inbox();
    const int W = t.width(), x = 8, w = W - 16, strip = Theme::large() ? 24 : 16, z = Theme::upSize(1);
    char rows[4][48], stamp[12], from[32];
    t.setTextSize(1);
    t.setTextWrap(false);
    Theme::bubbleFontOn(t);
    const uint8_t n = Theme::wrapText(t, MeshTalk::lineText(m), w - 16, rows, 4);
    const int lh = Theme::bubbleTextH() + 1, asc = Theme::bubbleAscent();
    const int h = strip + 6 + n * lh + 6, y = bottom - h;
    t.fillRect(x, y, w, h, Theme::TASKBAR);
    t.setTextColor(Theme::CYAN, Theme::TASKBAR);
    for (uint8_t i = 0; i < n; i++) { t.setCursor(x + 8, y + strip + 6 + i * lh + asc); t.print(rows[i]); }
    Theme::bubbleFontOff(t);
    t.setTextFont(1);
    t.fillRect(x, y, w, strip, Theme::RED);
    t.drawRect(x, y, w, h, Theme::RED);
    t.setTextSize((uint8_t)z);
    t.setTextColor(Theme::BLACK, Theme::RED);
    snprintf(from, sizeof from, "MESSAGE FROM %s", m.from);
    t.setCursor(x + 6, y + (strip - 7 * z) / 2);
    t.print(from);
    Clock::formatStamp(m.at, stamp, sizeof stamp);
    t.setCursor(x + w - 6 - t.textWidth(stamp), y + (strip - 7 * z) / 2);
    t.print(stamp);
    t.setTextSize(1);
    s_msgX0 = x; s_msgY0 = y; s_msgX1 = x + w; s_msgY1 = y + h;
}
#endif

// The big alert: most of the screen, between the title bar and the buttons,
// for the same nine seconds. The icon on the left, the type, the name and the
// signal beside it, large enough to read from across a desk.
static void drawAlertBig(TFT_eSPI& t, int barY, uint32_t now) {
    const Detection& d = s_alert;
    const uint16_t c = Theme::colorFor(d.type);
    s_cardX = 8;
    s_cardY = Theme::TITLE_ICON_BAND_H + 2;
    s_cardW = t.width() - 16;
    s_cardH = barY - 6 - s_cardY;
    const int x = s_cardX, y = s_cardY, cw = s_cardW, ch = s_cardH;
    const bool lit = (now - s_alertAt > 2000) || ((now / 250) & 1);
    const uint16_t edge = lit ? c : Theme::W95_SHADOW;
    t.fillRoundRect(x, y, cw, ch, 6, Theme::BG);
    t.drawRoundRect(x, y, cw, ch, 6, edge);
    t.drawRoundRect(x + 1, y + 1, cw - 2, ch - 2, 5, edge);
    // Stacked and centred: the icon on top, then the type, the name and the
    // signal. Some icons (the drone's rotors, META's glasses) reach well past
    // their half-size sideways, so centring is what keeps them inside the box,
    // and the name gets the card's whole width.
    const int s = ch >= 200 ? 30 : ch >= 150 ? 24 : 18;      // the icon's half-size
    const int inner = cw - 20;                               // text width inside the border
    const int sz = inner >= 11 * 18 ? 3 : 2;                 // the type's size
    const int cpl = inner / 12;                              // size-2 characters per line
    char ty[16], who[24], pv[40], sig[16];
    snprintf(ty, sizeof ty, "%.11s", Plain::shortName(d));
    snprintf(who, sizeof who, "%.*s", cpl > 23 ? 23 : cpl,
             d.name[0] ? Privacy::name(d.name, pv, sizeof pv) : vendorText(d));
    snprintf(sig, sizeof sig, "%d dBm", d.rssi);
    const int blockH = 2 * s + 12 + sz * 8 + 8 + 16 + 6 + 16;
    int yy = y + (ch - 12 - blockH) / 2;
    const int cx = x + cw / 2;
    Theme::drawDetectionIcon(t, d, cx, yy + s, s);
    yy += 2 * s + 12;
    t.setTextSize(sz);
    t.setTextColor(c, Theme::BG);
    t.setCursor(cx - t.textWidth(ty) / 2, yy); t.print(ty);
    yy += sz * 8 + 8;
    t.setTextSize(2);
    t.setTextColor(Theme::WHITE, Theme::BG);
    t.setCursor(cx - t.textWidth(who) / 2, yy); t.print(who);
    yy += 16 + 6;
    t.setTextColor(Theme::CYAN, Theme::BG);
    t.setCursor(cx - t.textWidth(sig) / 2, yy); t.print(sig);
    t.setTextSize(1);
    const char* hint = "TAP TO OPEN";
    t.setTextColor(Theme::W95_SHADOW, Theme::BG);
    t.setCursor(x + (cw - t.textWidth(hint)) / 2, y + ch - 12);
    t.print(hint);
}

// compact: the narrow version that fits beside the clock's plate at the
// top right, for when the message box has the bottom of the screen.
static void drawAlertCard(TFT_eSPI& t, int barY, uint32_t now, bool compact, int leftX) {
    if (!uiDeskAlertUp(now)) return;
    const Detection& d = s_alert;
    const uint16_t c = Theme::colorFor(d.type);
    // Bottom left, just above the buttons: off the clock's face.
    if (Settings::deskAlertBig() && !compact) { drawAlertBig(t, barY, now); drawWaiting(t); return; }
    s_cardW = compact ? 72 : CARD_W;
    s_cardH = CARD_H;
    s_cardX = compact ? t.width() - s_cardW - 4 : leftX;
    s_cardY = compact ? 18 : barY - CARD_H - 4;
    const int x = s_cardX, y = s_cardY;
    const int cw = s_cardW;
    // The border blinks for the first two seconds, then holds.
    const bool lit = (now - s_alertAt > 2000) || ((now / 250) & 1);
    t.fillRoundRect(x, y, cw, CARD_H, 4, Theme::BG);
    t.drawRoundRect(x, y, cw, CARD_H, 4, lit ? c : Theme::W95_SHADOW);
    Theme::drawDetectionIcon(t, d, x + (compact ? 10 : 12), y + CARD_H / 2, compact ? 7 : 8);
    t.setTextSize(1);
    // The three lines sit against the card's right edge, so whatever their
    // length the icon on the left keeps its own room; the caps below keep
    // the longest line clear of it. Seven characters on the compact card,
    // eleven on the full one.
    const int right = x + cw - 4;
    auto printRight = [&](const char* s, int ty, uint16_t color) {
        t.setTextColor(color, Theme::BG);
        t.setCursor(right - t.textWidth(s), ty);
        t.print(s);
    };
    char ty[13];
    snprintf(ty, sizeof ty, compact ? "%.7s" : "%.11s", Plain::shortName(d));
    printRight(ty, y + 4, c);
    // The device's own name where it has one, else the vendor; what fits.
    char who[13];
    char pv[40];
    snprintf(who, sizeof who, compact ? "%.7s" : "%.11s", d.name[0] ? Privacy::name(d.name, pv, sizeof pv) : vendorText(d));
    printRight(who, y + 15, Theme::WHITE);
    char sig[16];
    snprintf(sig, sizeof sig, "%d dBm", d.rssi);
    printRight(sig, y + 26, Theme::CYAN);
    drawWaiting(t);
}

// The block runs out wherever you are: in the LOG or on a hunt it used to
// wait for the desk to come back, and its five minutes started then.
uint8_t uiDeskTimerTick(uint32_t now, bool onDesk) {
    (void)onDesk;
    if (s_timer == Timer::IDLE || !due(now, s_timerEnd)) return 0;
    s_chimeAt = now;
    if (s_timer == Timer::FOCUS) {
        s_timer = Timer::BREAK;
        s_timerEnd = now + BREAK_MS;
        return 1;
    }
    s_timer = Timer::IDLE;
    return 2;
}

void uiDeskTapTimer(uint32_t now) {
    if (s_timer == Timer::IDLE) {
        s_timer = Timer::FOCUS;
        s_timerEnd = now + FOCUS_MS;
    } else {
        // A running block is stopped by a tap, no confirmation: the cost of
        // a stray tap is one more tap.
        s_timer = Timer::IDLE;
    }
}

void uiDeskTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool advance) {
    (void)advance;
    const int w = t.width(), h = t.height();
    const Theme::ButtonBarGeom bar = Theme::computeButtonBar(w, h);
    // The block runs out on its own; that is what somebody is waiting for, so
    // it is the first thing that happens.
    uiDeskTimerTick(now, true);
    // A clock, the date and one line of state.
    Serious::desk(t, eng, s_timer == Timer::IDLE ? -1 : (int32_t)(s_timerEnd - now), s_timer == Timer::BREAK, bar.y - 4);
#if SQUACH_MESH
    drawMessage(t, bar.y - 4, now);
#endif
    int tx, ty, tw, th, bx, bw, gx, gy, gs;
    char lbl[16];
    timerRects(w, h, tx, ty, tw, th, bx, bw);
    timerLabel(lbl, sizeof lbl, now);
    gearRect(w, h, gx, gy, gs);
    Theme::drawButton(t, tx, ty, tw, th, lbl, s_timer != Timer::IDLE);
    Theme::drawButton(t, bx, ty, bw, th, "MODE", false);
    Theme::drawButton(t, gx, gy, gs, gs, "", false);
    drawGear(t, gx + gs / 2, gy + gs / 2, gs / 2 - 5, Theme::CYAN, Theme::BG);
    drawAlertCard(t, bar.y, now, false, 4);      // over everything
}

bool uiDeskHitMessage(int x, int y) {
#if SQUACH_MESH
    if (s_msgX1 > s_msgX0 && x >= s_msgX0 && x < s_msgX1 && y >= s_msgY0 && y < s_msgY1) {
        MeshTalk::markRead();
        s_msgSeenAt = MeshTalk::inbox().at;
        s_msgSeen   = true;
        s_msgX1 = s_msgY1 = 0;
        return true;
    }
#else
    (void)x; (void)y;
#endif
    return false;
}

bool uiDeskHitTimer(int x, int y, int screenW, int screenH) {
    int tx, ty, tw, th, bx, bw;
    timerRects(screenW, screenH, tx, ty, tw, th, bx, bw);
    return x >= tx && x <= tx + tw && y >= ty && y <= ty + th;
}


bool uiDeskHitSettings(int x, int y, int screenW, int screenH) {
    int gx, gy, gs;
    gearRect(screenW, screenH, gx, gy, gs);
    return x >= gx && x <= gx + gs && y >= gy && y <= gy + gs;
}

uint8_t uiDeskStops(int screenW, int screenH, uint32_t now, int16_t* xs, int16_t* ys, uint8_t cap) {
    uint8_t n = 0;
    auto add = [&](int x, int y) { if (n < cap) { xs[n] = (int16_t)x; ys[n] = (int16_t)y; n++; } };
#if SQUACH_MESH
    if (s_msgX1 > s_msgX0) add((s_msgX0 + s_msgX1) / 2, (s_msgY0 + s_msgY1) / 2);
#endif
    if (uiDeskAlertUp(now)) add(s_cardX + s_cardW / 2, s_cardY + s_cardH / 2);
    if (s_waitN && s_nextW && uiDeskAlertUp(now)) add(s_nextX + s_nextW / 2, s_nextY + s_nextH / 2);
    int tx, ty, tw, th, bx, bw;
    timerRects(screenW, screenH, tx, ty, tw, th, bx, bw);
    add(tx + tw / 2, ty + th / 2);                 // FOCUS
    add(bx + bw / 2, ty + th / 2);                 // BACK
    int gx, gy, gs;
    gearRect(screenW, screenH, gx, gy, gs);
    add(gx + gs / 2, gy + gs / 2);                 // the gear: settings
    return n;
}

bool uiDeskHitBack(int x, int y, int screenW, int screenH) {
    int tx, ty, tw, th, bx, bw;
    timerRects(screenW, screenH, tx, ty, tw, th, bx, bw);
    return x >= bx && x <= bx + bw && y >= ty && y <= ty + th;
}
