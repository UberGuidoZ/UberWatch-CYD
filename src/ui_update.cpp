// SquachWatch-CYD — the UPDATE FIRMWARE screen. See include/ui_update.h.
#include "ui_update.h"
#include "ota_core.h"
#include "ota_ble.h"
#include "ota_wifi.h"
#include "updates.h"
#include "uw_ota.h"
#include "brand.h"
#include "theme.h"
#include "privacy.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

#include "board_qr.h"

namespace {

const bool WIFI_ON = UW_UPDATES;
#define BT_ON (UW_UPDATES && OtaBle::available())

bool s_askSwitch = false;
bool s_askWifi   = false;   // UPDATE OVER WIFI (uw_ota.h)
bool s_going     = false;
bool s_showQr    = false;
bool s_qrUpdater = false;   // the code up is the web updater's, not the repo's

int slop() { return Theme::compact() ? 2 : 6; }   // the small grid's buttons are 6 px apart
const int ROW_GAP = 3;
// A size up on the large panels, where the text is the 16-row body font.
int btnH()  { return Theme::dialogBtnH(28); }
int rowY0() { return Theme::large() ? 44 : 36; }
int rowH()  { return Theme::large() ? 30 : 24; }

// One place for every button position, shared by drawing and hit testing so
// the two cannot drift apart.
struct Geom {
    int x, w;                          // the wide buttons
    int wifiY, btY, squadY, switchY;   // switchY is INSTALL's too
    int mw, mh;                        // the menu's four: size, then where across
    int wifiX, btX, squadX, goX, goY;
    int backX, backY, backW;
};

Geom geom(TFT_eSPI& t) {
    const int w = t.width(), h = t.height();
    Geom g;
    g.w = w - 32;
    if (g.w > (Theme::large() ? 300 : 230)) g.w = Theme::large() ? 300 : 230;
    g.x     = (w - g.w) / 2;
    g.backW = Theme::large() ? 140 : 110;
    g.backX = (w - g.backW) / 2;
    g.backY = h - btnH() - 6;
    g.switchY = g.backY - btnH() - 8;
    g.squadY  = OtaCore::otherVersion() ? g.switchY - btnH() - 8 : g.switchY;
    // Stacked upward from SQUAD: Bluetooth only where the board has it (the
    // CYDs dropped it; see nimble_flags_cyd), and WiFi takes its place.
#if SQUACH_MESH
    int above = g.squadY - btnH() - 8;
#else
    int above = g.squadY;
#endif
    g.btY     = above;
    if (BT_ON) above -= btnH() + 8;
    g.wifiY   = UW_UPDATES ? above : g.squadY;
    g.mw = g.w; g.mh = btnH();
    g.wifiX = g.btX = g.squadX = g.goX = g.x;
    g.goY = g.switchY;
    if (Theme::compact()) {
        // 135 rows: a column of four ran off the top, so two by two.
        g.mw = (w - 22) / 2; g.mh = 26;
        int k = 0;
        auto put = [&](int& bx, int& by) { bx = 8 + (k % 2) * (g.mw + 6); by = 38 + (k / 2) * (g.mh + 5); k++; };
#if !defined(STICKS3)
        if (WIFI_ON) put(g.wifiX, g.wifiY);
#endif
        if (BT_ON) put(g.btX, g.btY);
#if SQUACH_MESH
        if (WIFI_ON) put(g.squadX, g.squadY);
#endif
        if (OtaCore::otherVersion()) put(g.goX, g.goY);
    }
    return g;
}

// A row of equal buttons along the bottom edge.
struct Row { int n, y, w, x[3]; };

Row bottomRow(TFT_eSPI& t, int n) {
    Row r;
    r.n = n;
    const int gap = 8, total = t.width() - 16;
    r.w = (total - (n - 1) * gap) / n;
    if (r.w > (Theme::large() ? 140 : 110)) r.w = Theme::large() ? 140 : 110;
    const int span = n * r.w + (n - 1) * gap;
    for (int i = 0; i < n; i++) r.x[i] = (t.width() - span) / 2 + i * (r.w + gap);
    r.y = t.height() - btnH() - 6;
    return r;
}

struct Panel { int x, y, w, h, yesX, noX, btnY, btnW; };

Panel panel(TFT_eSPI& t) {
    const int w = t.width(), h = t.height();
    Panel p;
    p.w = w - 24;
    if (p.w > (Theme::large() ? 340 : 270)) p.w = Theme::large() ? 340 : 270;
    p.h    = Theme::large() ? 140 : 112;
    p.x    = (w - p.w) / 2;
    p.y    = (h - p.h) / 2;
    p.btnW = Theme::large() ? 120 : 92;
    const int gap = 14;
    p.yesX = p.x + (p.w - (p.btnW * 2 + gap)) / 2;
    p.noX  = p.yesX + p.btnW + gap;
    p.btnY = p.y + p.h - btnH() - 10;
    return p;
}

bool in(int x, int y, int bx, int by, int bw, int bh) {
    return x >= bx - slop() && x <= bx + bw + slop() && y >= by - slop() && y <= by + bh + slop();
}

int lineH(TFT_eSPI& t) { return t.fontHeight() + 2; }

void label(TFT_eSPI& t, int y, uint16_t c, const char* s) {
    t.setTextColor(c, Theme::BG);
    t.setCursor(8, y);
    t.print(s);
}

void centred(TFT_eSPI& t, int y, uint16_t c, const char* s) {
    t.setTextColor(c, Theme::BG);
    t.setCursor((t.width() - t.textWidth(s)) / 2, y);
    t.print(s);
}

// Wrapped paragraph, left-aligned. Returns the y below it.
int para(TFT_eSPI& t, int y, uint16_t c, const char* s) {
    const int charW = t.textWidth("M");
    int maxW = t.width() - 16;
    if (maxW > 47 * charW) maxW = 47 * charW;
    char lines[6][48];
    const uint8_t n = Theme::wrapText(t, s, maxW, lines, 6);
    t.setTextColor(c, Theme::BG);
    for (uint8_t i = 0; i < n; i++) {
        t.setCursor(8, y);
        t.print(lines[i]);
        y += lineH(t);
    }
    return y;
}

void pair(TFT_eSPI& t, int y, const char* k, const char* v) {
    t.setTextColor(Theme::CYAN, Theme::BG);
    t.setCursor(8, y);
    t.print(k);
    t.setTextColor(Theme::WHITE, Theme::BG);
    t.setCursor(8 + t.textWidth("RUNNING   ") + 4, y);
    t.print(v);
}

void backButton(TFT_eSPI& t, const char* lab) {
    const Geom g = geom(t);
    Theme::drawPageButton(t, g.backX, g.backY, g.backW, btnH(), lab, false);
}

void drawBar(TFT_eSPI& t, int y, uint8_t pct) {
    const int x = 16, w = t.width() - 32, h = 16;
    t.drawRect(x, y, w, h, Theme::CYAN);
    const int fill = (w - 4) * pct / 100;
    t.fillRect(x + 2, y + 2, fill, h - 4, Theme::VAPOR_PINK);
    t.fillRect(x + 2 + fill, y + 2, (w - 4) - fill, h - 4, Theme::BG);
}

// ---- the menu -----------------------------------------------------------------

void drawMenu(TFT_eSPI& t) {
    const Geom g = geom(t);
    const char* other = OtaCore::otherVersion();
    const bool small = Theme::compact();
    if (small) {
        Theme::textPanel(t, 18, 16);
        pair(t, 22, "RUNNING", OtaCore::runningVersion());
    } else {
        Theme::textPanel(t, Theme::titleBarH() + 4, 2 * lineH(t) + 8);
        int y = Theme::titleBarH() + 9;
        pair(t, y, "RUNNING", OtaCore::runningVersion());
        y += lineH(t);
        pair(t, y, "KEPT TOO", other ? other : "nothing to go back to");
        const bool out = UW_OTA_UI && OtaCore::availableVersion()[0];
        if (!UW_UPDATES) {
            // What the buttons would have said, and whose it is.
            const int two = t.textWidth(BRAND_CREDIT) > t.width() - 8;   // upright, the credit takes two lines
            const int y0 = Theme::titleBarH() + 2 * lineH(t) + 20, y1 = (UW_OTA_UI ? g.wifiY : other ? g.goY : g.backY) - 8, room = y1 - y0 - lineH(t) * (3 + two) - 6;
            const int f = room > 140 ? 140 : room;
            if (f >= 32) Brand::figure(t, t.width() / 2, y0 + f / 2, f);
            centred(t, y1 - (3 + two) * lineH(t), Theme::WHITE, BRAND_NAME ", " BRAND_OWNER " EDITION");
            if (two) centred(t, y1 - 3 * lineH(t), Theme::WHITE, BRAND_CREDIT_A);
            centred(t, y1 - 2 * lineH(t), Theme::WHITE, two ? BRAND_CREDIT_B : BRAND_CREDIT);
            char av[40];
            snprintf(av, sizeof av, "v%.16s is out.", OtaCore::availableVersion());
            centred(t, y1 - lineH(t), out ? Theme::AMBER : Theme::VAPOR_PINK, out ? av : UW_WEB_UPDATER ? "For USB, press UPDATER." : "New versions go on over USB.");
        }
    }

#if !defined(STICKS3)   // the StickS3 has no way to type a WiFi password: Bluetooth only
    if (WIFI_ON) Theme::drawPageButton(t, g.wifiX, g.wifiY, g.mw, g.mh, small ? "OVER WIFI" : "UPDATE OVER WIFI", false, 'w');
#endif
    if (BT_ON)
        Theme::drawPageButton(t, g.btX, g.btY, g.mw, g.mh, small ? "BLUETOOTH" : "UPDATE OVER BLUETOOTH", false, 'b');
#if UW_OTA_UI && !UW_UPDATES
    Theme::drawPageButton(t, g.wifiX, g.wifiY, g.mw, g.mh, small ? "OVER WIFI" : "UPDATE OVER WIFI", false, 'w');
#endif
#if SQUACH_MESH
    if (WIFI_ON) Theme::drawPageButton(t, g.squadX, g.squadY, g.mw, g.mh, small ? "UMESH" : "UPDATE UBERMESH", false, 's');
#endif
    if (other) {
        char b[40];
        snprintf(b, sizeof b, small ? "TO %.12s" : "GO BACK TO %.20s", other);
        Theme::drawPageButton(t, g.goX, g.goY, g.mw, g.mh, b, false, '<');
    }
    if (boardQr().n) {
        const Row r = bottomRow(t, UW_WEB_UPDATER ? 3 : 2);
        Theme::drawPageButton(t, r.x[0], r.y, r.w, btnH(), "BACK", false);
#if UW_WEB_UPDATER
        Theme::drawPageButton(t, r.x[1], r.y, r.w, btnH(), "UPDATER", false);
        Theme::drawPageButton(t, r.x[2], r.y, r.w, btnH(), "SOURCE", false);
#else
        Theme::drawPageButton(t, r.x[1], r.y, r.w, btnH(), UW_UPDATES ? "USB LINK" : "WEB LINK", false);
#endif
    } else {
        backButton(t, "BACK");
    }
}

// USB LINK: the code, as big as the screen allows, on a white card with the
// quiet zone a phone needs, and the link spelled out under it for anyone
// typing it instead. A tap anywhere closes it.
void drawQrPanel(TFT_eSPI& t) {
    const BoardQr q = s_qrUpdater ? updaterQr() : boardQr();
    if (!q.n) return;
    const int w = t.width(), h = t.height();
    t.fillRect(0, 0, w, h, Theme::BG);
    const int lh = lineH(t);
    const int top = 4 + lh + 4, bottom = h - 2 * lh - 8;
    const int quiet = 3;
    int sc = (bottom - top) / (q.n + 2 * quiet);
    const int scw = (w - 16) / (q.n + 2 * quiet);
    if (scw < sc) sc = scw;
    if (sc < 1) sc = 1;
    const int side = (q.n + 2 * quiet) * sc;
    const int x0 = (w - side) / 2, y0 = top + (bottom - top - side) / 2;
    centred(t, 4, Theme::VAPOR_PINK, s_qrUpdater ? "OPEN THIS ON A COMPUTER" : "SOURCE AND BUILDS");
    t.fillRect(x0, y0, side, side, 0xFFFF);
    const int rowBytes = (q.n + 7) / 8;
    for (int yy = 0; yy < q.n; yy++) {
        const uint8_t* row = q.bits + yy * rowBytes;
        for (int xx = 0; xx < q.n; xx++)
            if (row[xx >> 3] & (0x80 >> (xx & 7)))
                t.fillRect(x0 + (quiet + xx) * sc, y0 + (quiet + yy) * sc, sc, sc, 0x0000);
    }
    const char* link = q.url;
    if (!strncmp(link, "https://", 8)) link += 8;
    if (t.textWidth(link) > w - 8 && strchr(link, '/')) link = strchr(link, '/') + 1;
    centred(t, h - 2 * lh - 4, Theme::WHITE, link);
    centred(t, h - lh - 2, Theme::CYAN, "TAP TO CLOSE");
}

void drawAskWifi(TFT_eSPI& t) {
    const Panel p = panel(t);
    Theme::dimRegion(t, 0, 0, t.width(), t.height(), 140);
    t.fillRect(p.x, p.y, p.w, p.h, Theme::BG);
    t.drawRect(p.x, p.y, p.w, p.h, Theme::CYAN);
    int y = p.y + 8;
    auto say = [&](const char* s, uint16_t c) { t.setTextColor(c, Theme::BG); t.setCursor(p.x + (p.w - t.textWidth(s)) / 2, y); t.print(s); y += lineH(t); };
    say("UPDATE OVER WIFI?", Theme::AMBER);
    y += 3;
    say("It restarts and gets the newest", Theme::WHITE);
    say("version. A minute or two.", Theme::WHITE);
    say("Plug it in. Settings stay.", Theme::WHITE);
    Theme::drawPageButton(t, p.yesX, p.btnY, p.btnW, btnH(), "UPDATE", false);
    Theme::drawPageButton(t, p.noX,  p.btnY, p.btnW, btnH(), "CANCEL", false);
}

void drawSwitchPanel(TFT_eSPI& t) {
    const Panel p = panel(t);
    Theme::dimRegion(t, 0, 0, t.width(), t.height(), 140);
    t.fillRect(p.x, p.y, p.w, p.h, Theme::BG);
    t.drawRect(p.x, p.y, p.w, p.h, Theme::CYAN);
    char head[40];
    snprintf(head, sizeof head, "SWITCH TO %.20s?", OtaCore::otherVersion() ? OtaCore::otherVersion() : "");
    int y = p.y + 10;
    t.setTextColor(Theme::AMBER, Theme::BG);
    t.setCursor(p.x + (p.w - t.textWidth(head)) / 2, y);
    t.print(head);
    y += lineH(t) + 4;
    const char* l1 = "Restarts into the other version.";
    const char* l2 = "Your settings stay.";
    t.setTextColor(Theme::WHITE, Theme::BG);
    t.setCursor(p.x + (p.w - t.textWidth(l1)) / 2, y); t.print(l1);
    y += lineH(t);
    t.setCursor(p.x + (p.w - t.textWidth(l2)) / 2, y); t.print(l2);
    Theme::drawPageButton(t, p.yesX, p.btnY, p.btnW, btnH(), "SWITCH", false);
    Theme::drawPageButton(t, p.noX,  p.btnY, p.btnW, btnH(), "CANCEL", false);
}

// ---- shared progress screens --------------------------------------------------

// The bar and the numbers under it, painted over whatever is there. The
// numbers are padded to a fixed width and drawn with a background colour, so
// a shorter string never leaves the tail of a longer one behind and nothing
// has to be cleared first.
int progressLive(TFT_eSPI& t, uint32_t got, uint32_t total, uint8_t pct) {
    int y = 24 + lineH(t) + 8;
    drawBar(t, y, pct);
    y += 24;
    char b[40];
    const int n = snprintf(b, sizeof b, "%lu of %lu KB   %u%%", (unsigned long)(got / 1024),
                           (unsigned long)(total / 1024), (unsigned)pct);
    const int FIELD = 30;
    char padded[FIELD + 1];
    const int left = n < FIELD ? (FIELD - n) / 2 : 0;
    snprintf(padded, sizeof padded, "%*s%s%*s", left, "", b, FIELD - n - left > 0 ? FIELD - n - left : 0, "");
    t.setTextColor(Theme::WHITE, Theme::BG);
    t.setCursor((t.width() - FIELD * t.textWidth("M")) / 2, y);
    t.print(padded);
    return y;
}

void drawProgress(TFT_eSPI& t, const char* head, uint32_t got, uint32_t total, uint8_t pct, const char* note) {
    label(t, 24, Theme::AMBER, head);
    int y = progressLive(t, got, total, pct);
    y += lineH(t) + 8;
    para(t, y, Theme::WHITE, note);
    backButton(t, "CANCEL");
}

void drawFinishing(TFT_eSPI& t, const char* head, uint16_t c, bool restarting) {
    int y = 24;
    label(t, y, c, head);
    y += lineH(t) + 8;
    drawBar(t, y, 100);
    y += 26;
    if (restarting) {
        label(t, y, Theme::WHITE, "Restarting now.");
        y += lineH(t) + 4;
        para(t, y, Theme::AMBER,
             "When it comes back, leave it on for 30 seconds so it can confirm the new version.");
    }
}

// ---- Bluetooth ----------------------------------------------------------------

void drawBtWaiting(TFT_eSPI& t, bool connected) {
    const Geom g = geom(t);
    int y = 22;
    if (!connected)                  label(t, y, Theme::AMBER, "WAITING FOR YOUR BROWSER");
    else if (OtaBle::codeAccepted()) label(t, y, Theme::CYAN,  "CODE ACCEPTED - GETTING READY");
    else                             label(t, y, Theme::CYAN,  "CONNECTED - TYPE THE CODE");
    y += lineH(t) + 4;
    label(t, y, Theme::WHITE, "On a computer or Android phone,");
    y += lineH(t);
    label(t, y, Theme::WHITE, "open");
    t.setTextColor(Theme::CYAN, Theme::BG);
    t.print(" " BRAND_SITE);
    y += lineH(t);
    label(t, y, Theme::WHITE, "press CONNECT and pick");
    y += lineH(t);
    label(t, y, Theme::CYAN, OtaBle::deviceName());
    y += lineH(t) + 4;
    label(t, y, Theme::WHITE, "Then type this code:");
    y += lineH(t) + 2;

    char code[16];
    const uint32_t c = OtaBle::pairingCode();
    snprintf(code, sizeof code, "%03lu %03lu", (unsigned long)(c / 1000), (unsigned long)(c % 1000));
    t.setTextFont(1); t.setTextSize(Theme::upSize(3));
    centred(t, y, Theme::VAPOR_PINK, code);
    y += t.fontHeight() + 6;
    Theme::bodyFontOn(t);
    if (y < g.backY - lineH(t) - 2) centred(t, y, Theme::W95_SHADOW, "Detection is paused on this screen.");
    backButton(t, "CANCEL");
}

void drawFailed(TFT_eSPI& t, const char* words, bool canRetry) {
    int y = 24;
    label(t, y, Theme::VAPOR_PINK, "UPDATE STOPPED");
    y += lineH(t) + 8;
    para(t, y, Theme::WHITE, words);
    if (canRetry) {
        const Row r = bottomRow(t, 2);
        Theme::drawPageButton(t, r.x[0], r.y, r.w, btnH(), "TRY AGAIN", false);
        Theme::drawPageButton(t, r.x[1], r.y, r.w, btnH(), "DONE", false);
    } else {
        backButton(t, "OK");
    }
}

void drawBt(TFT_eSPI& t) {
    switch (OtaBle::state()) {
        case OtaBle::State::WAITING:   drawBtWaiting(t, false); break;
        case OtaBle::State::CONNECTED: drawBtWaiting(t, true);  break;
        case OtaBle::State::RECEIVING:
            drawProgress(t, "INSTALLING UPDATE", OtaBle::bytesReceived(), OtaBle::bytesExpected(),
                         OtaBle::percent(), "Keep it plugged in and close by, and leave the browser tab open. Alerts pause until it restarts.");
            break;
        case OtaBle::State::VERIFYING: drawFinishing(t, "CHECKING SIGNATURE...", Theme::AMBER, false); break;
        case OtaBle::State::DONE:      drawFinishing(t, "UPDATE INSTALLED", Theme::CYAN, true); break;
        case OtaBle::State::FAILED:    drawFailed(t, OtaBle::failureText(), false); break;
        default: break;
    }
}

// ---- WiFi ---------------------------------------------------------------------

int pickRowCount(TFT_eSPI& t) {
    const int bottom = bottomRow(t, 1).y - 6;
    int n = (bottom - rowY0()) / (rowH() + ROW_GAP);
    if (n > OtaWifi::netCount()) n = OtaWifi::netCount();
    return n < 0 ? 0 : n;
}

void signalBars(TFT_eSPI& t, int x, int yBottom, int8_t rssi) {
    const int bars = rssi >= -55 ? 4 : rssi >= -65 ? 3 : rssi >= -75 ? 2 : 1;
    for (int i = 0; i < 4; i++) {
        const int bh = 3 + i * 3;
        t.fillRect(x + i * 4, yBottom - bh, 3, bh, i < bars ? Theme::CYAN : Theme::W95_SHADOW);
    }
}

void drawPick(TFT_eSPI& t) {
    const int w = t.width();
    label(t, 22, Theme::VAPOR_PINK, "PICK YOUR WIFI");
    const int n = pickRowCount(t);
    if (!OtaWifi::netCount()) {
        para(t, rowY0() + 4, Theme::WHITE, "No networks found. Move closer to the router and press RESCAN.");
    }
    for (int i = 0; i < n; i++) {
        const OtaWifi::Net* net = OtaWifi::net((uint8_t)i);
        const int y = rowY0() + i * (rowH() + ROW_GAP);
        t.fillRect(8, y, w - 16, rowH(), Theme::BG);
        t.drawRect(8, y, w - 16, rowH(), Theme::PURPLE);
        const bool saved = OtaWifi::savedIndexOf(net->ssid) >= 0;
        const char* tag = saved ? "SAVED" : (net->open ? "OPEN" : "");
        const int tagW = tag[0] ? t.textWidth(tag) + 6 : 0;
        const int maxChars = (w - 16 - 12 - 20 - tagW) / t.textWidth("M");
        char name[40];
        char pv[40];
        snprintf(name, sizeof name, "%.*s", maxChars > 32 ? 32 : maxChars, Privacy::name(net->ssid, pv, sizeof pv));
        t.setTextColor(Theme::WHITE, Theme::BG);
        t.setCursor(14, y + (rowH() - t.fontHeight()) / 2);
        t.print(name);
        if (tag[0]) {
            t.setTextColor(saved ? Theme::CYAN : Theme::AMBER, Theme::BG);
            t.setCursor(w - 16 - 20 - tagW, y + (rowH() - t.fontHeight()) / 2);
            t.print(tag);
        }
        signalBars(t, w - 16 - 16, y + rowH() - 5, net->rssi);
    }
    const Row r = bottomRow(t, 2);
    Theme::drawPageButton(t, r.x[0], r.y, r.w, btnH(), "RESCAN", false);
    Theme::drawPageButton(t, r.x[r.n - 1], r.y, r.w, btnH(), "CANCEL", false);
}



void drawReady(TFT_eSPI& t) {
    const Geom g = geom(t);
    const bool same = OtaWifi::upToDate();
    int y = 22;
    label(t, y, same ? Theme::CYAN : Theme::VAPOR_PINK, same ? "YOU'RE UP TO DATE" : "UPDATE AVAILABLE");
    y += lineH(t) + 6;
    pair(t, y, "LATEST", OtaWifi::latestVersion());
    y += lineH(t);
    pair(t, y, "RUNNING", OtaCore::runningVersion());
    y += lineH(t);
    y += 6;
    para(t, y, Theme::W95_SHADOW, "Bluetooth and detection stay off until the board restarts.");
    char b[40];
    snprintf(b, sizeof b, "%s %.20s", same ? "REINSTALL" : "INSTALL", OtaWifi::latestVersion());
    Theme::drawPageButton(t, g.x, g.switchY, g.w, btnH(), b, false);
    backButton(t, "CANCEL");
}

void drawWifi(TFT_eSPI& t) {
    switch (OtaWifi::state()) {
        case OtaWifi::State::SCANNING:
            label(t, 24, Theme::AMBER, "LOOKING FOR WIFI...");
            backButton(t, "CANCEL");
            break;
        case OtaWifi::State::PICK:
            drawPick(t);
            break;
        case OtaWifi::State::CONNECTING: {
            char b[48];
            snprintf(b, sizeof b, "JOINING %.28s...", OtaWifi::network());
            label(t, 24, Theme::AMBER, b);
            para(t, 24 + lineH(t) + 8, Theme::WHITE,
                 "Bluetooth and detection are off until the board restarts, to make room for the download.");
            backButton(t, "CANCEL");
            break;
        }
        case OtaWifi::State::CHECKING:
            label(t, 24, Theme::AMBER, "CHECKING FOR UPDATES...");
            backButton(t, "CANCEL");
            break;
        case OtaWifi::State::READY:
            drawReady(t);
            break;
        case OtaWifi::State::DOWNLOADING:
            drawProgress(t, "DOWNLOADING UPDATE",
                         OtaWifi::bytesReceived(), OtaWifi::bytesExpected(), OtaWifi::percent(),
                         OtaWifi::refreshing() ? "The updater first, once. UberWatch itself is not touched."
                                             : "Keep it plugged in and near your WiFi. Alerts pause until it restarts.");
            break;
        case OtaWifi::State::VERIFYING:
            drawFinishing(t, "CHECKING SIGNATURE...", Theme::AMBER, false);
            break;
        case OtaWifi::State::DONE:      drawFinishing(t, OtaCore::updaterLayout() ? "RESTARTING TO UPDATE" : "UPDATE INSTALLED",
                                                      Theme::CYAN, true); break;
        case OtaWifi::State::FAILED:    drawFailed(t, OtaWifi::failureText(), OtaWifi::canTryAgain()); break;
        default: break;
    }
}

}  // namespace

void uiUpdateInit(TFT_eSPI& t) {
    OtaCore::refreshOther();
    s_askSwitch = false;
    s_askWifi = s_going = false;
    s_showQr = false;
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

void uiUpdateAskSwitch(bool ask) { s_askSwitch = ask; }
void uiUpdateAskWifi(bool ask)   { s_askWifi = ask; }
void uiUpdateGoing()             { s_askWifi = false; s_going = true; }
void uiUpdateShowQr(bool show, bool updater) { s_showQr = show && boardQr().n; s_qrUpdater = updater; }
uint8_t uiUpdatePanels()         { return (uint8_t)((s_askSwitch ? 1 : 0) | (s_showQr ? 2 : 0) | (s_askWifi ? 4 : 0)); }

static void tickBody(TFT_eSPI& t, uint32_t now, bool full);

// The body font is on for the whole tick and off again on every way out, so
// whatever draws next starts from the system font it expects.
void uiUpdateTick(TFT_eSPI& t, uint32_t now, bool full) {
    Theme::bodyFontOn(t);
    tickBody(t, now, full);
    Theme::bodyFontOff(t);
}

static void tickBody(TFT_eSPI& t, uint32_t now, bool full) {
    if (!full) {
        t.setTextWrap(false);
        if (OtaWifi::state() == OtaWifi::State::DOWNLOADING ||
            (OtaWifi::state() == OtaWifi::State::PACKS && OtaWifi::bytesExpected()))
            progressLive(t, OtaWifi::bytesReceived(), OtaWifi::bytesExpected(), OtaWifi::percent());
        else if (OtaBle::state() == OtaBle::State::RECEIVING)
            progressLive(t, OtaBle::bytesReceived(), OtaBle::bytesExpected(), OtaBle::percent());
        return;
    }
    // The scene is for the menu alone: once a radio is up for the download,
    // every byte and every frame belongs to that.
    if (OtaWifi::state() == OtaWifi::State::OFF && OtaBle::state() == OtaBle::State::OFF && !OtaCore::restartPending() && !s_showQr)
        Theme::pageGround(t);
    else t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
    Theme::drawTitleBar(t, ">> FIRMWARE <<");
    Theme::titleStrip(t, "FIRMWARE");
    Theme::bodyFontOn(t);   // the title bar leaves the system font behind
    t.setTextWrap(false);

    const bool wifiOn = OtaWifi::state() != OtaWifi::State::OFF;
    const bool btOn   = OtaBle::state()  != OtaBle::State::OFF;
    const bool busyInstalling = (wifiOn && OtaWifi::state() >= OtaWifi::State::VERIFYING &&
                                 OtaWifi::state() != OtaWifi::State::FAILED) ||
                                (btOn && OtaBle::state() == OtaBle::State::DONE);
    if (OtaCore::restartPending() && !busyInstalling) {
        label(t, 24, Theme::CYAN, "RESTARTING");
        para(t, 24 + lineH(t) + 8, Theme::WHITE,
             s_going ? "The update starts when it comes back. Keep it plugged in." : OtaCore::otherVersion() && !wifiOn && !btOn
                 ? "Switching to the other version. Leave it on for 30 seconds after it comes back."
                 : "Detection and Bluetooth come back after the restart.");
        return;
    }
    if (wifiOn) { drawWifi(t); return; }
    if (btOn)   { drawBt(t);   return; }
    if (s_showQr) { drawQrPanel(t); return; }
    drawMenu(t);
    if (s_askSwitch) drawSwitchPanel(t);
    if (s_askWifi)   drawAskWifi(t);
}

UpdateHit uiUpdateHitTest(TFT_eSPI& t, int x, int y, int* netIndex) {
    if (OtaCore::restartPending()) return UpdateHit::NONE;
    const Geom g = geom(t);
    const bool onBack = in(x, y, g.backX, g.backY, g.backW, btnH());

    const OtaWifi::State ws = OtaWifi::state();
    if (ws != OtaWifi::State::OFF) {
        switch (ws) {
            case OtaWifi::State::PICK: {
                const int n = pickRowCount(t);
                for (int i = 0; i < n; i++) {
                    const int ry = rowY0() + i * (rowH() + ROW_GAP);
                    if (y >= ry && y < ry + rowH() + ROW_GAP && x >= 8 && x <= t.width() - 8) {
                        if (netIndex) *netIndex = i;
                        return UpdateHit::NETWORK;
                    }
                }
                const Row r = bottomRow(t, 2);
                if (in(x, y, r.x[0], r.y, r.w, btnH())) return UpdateHit::RESCAN;
                if (in(x, y, r.x[r.n - 1], r.y, r.w, btnH())) return UpdateHit::CANCEL;
                return UpdateHit::NONE;
            }
            case OtaWifi::State::READY:
                if (in(x, y, g.x, g.switchY, g.w, btnH())) return UpdateHit::INSTALL;
                return onBack ? UpdateHit::CANCEL : UpdateHit::NONE;
            case OtaWifi::State::FAILED:
                if (OtaWifi::canTryAgain()) {
                    const Row r = bottomRow(t, 2);
                    if (in(x, y, r.x[0], r.y, r.w, btnH())) return UpdateHit::TRY_AGAIN;
                    if (in(x, y, r.x[1], r.y, r.w, btnH())) return UpdateHit::OK;
                    return UpdateHit::NONE;
                }
                return onBack ? UpdateHit::OK : UpdateHit::NONE;
            case OtaWifi::State::SCANNING:
            case OtaWifi::State::CONNECTING:
            case OtaWifi::State::CHECKING:
            case OtaWifi::State::DOWNLOADING:
                return onBack ? UpdateHit::CANCEL : UpdateHit::NONE;
            default:
                return UpdateHit::NONE;
        }
    }

    switch (OtaBle::state()) {
        case OtaBle::State::OFF:
            if (s_showQr) return UpdateHit::QR_CLOSE;
            if (s_askSwitch) {
                const Panel p = panel(t);
                if (in(x, y, p.yesX, p.btnY, p.btnW, btnH())) return UpdateHit::SWITCH_CONFIRM;
                if (in(x, y, p.noX,  p.btnY, p.btnW, btnH())) return UpdateHit::SWITCH_CANCEL;
                return UpdateHit::NONE;
            }
            if (s_askWifi) {
                const Panel p = panel(t);
                if (in(x, y, p.yesX, p.btnY, p.btnW, btnH())) return UpdateHit::OTA_CONFIRM;
                if (in(x, y, p.noX,  p.btnY, p.btnW, btnH())) return UpdateHit::OTA_CANCEL;
                return UpdateHit::NONE;
            }
            if (UW_OTA_UI && !UW_UPDATES && in(x, y, g.wifiX, g.wifiY, g.mw, g.mh)) return UpdateHit::OTA_ASK;
#if !defined(STICKS3)
            if (WIFI_ON && in(x, y, g.wifiX, g.wifiY, g.mw, g.mh)) return UpdateHit::WIFI_START;
#endif
            if (BT_ON && in(x, y, g.btX, g.btY, g.mw, g.mh)) return UpdateHit::BT_START;
#if SQUACH_MESH
            if (WIFI_ON && in(x, y, g.squadX, g.squadY, g.mw, g.mh)) return UpdateHit::SQUAD_START;
#endif
            if (OtaCore::otherVersion() && in(x, y, g.goX, g.goY, g.mw, g.mh)) return UpdateHit::SWITCH;
            if (boardQr().n) {
                const Row r = bottomRow(t, UW_WEB_UPDATER ? 3 : 2);
                if (in(x, y, r.x[0], r.y, r.w, btnH())) return UpdateHit::BACK;
#if UW_WEB_UPDATER
                if (in(x, y, r.x[1], r.y, r.w, btnH())) return UpdateHit::QR_UPDATER;
#endif
                if (in(x, y, r.x[r.n - 1], r.y, r.w, btnH())) return UpdateHit::QR_SHOW;
                return UpdateHit::NONE;
            }
            return onBack ? UpdateHit::BACK : UpdateHit::NONE;
        case OtaBle::State::WAITING:
        case OtaBle::State::CONNECTED:
        case OtaBle::State::RECEIVING:
            return onBack ? UpdateHit::CANCEL : UpdateHit::NONE;
        case OtaBle::State::FAILED:
            return onBack ? UpdateHit::OK : UpdateHit::NONE;
        default:
            return UpdateHit::NONE;
    }
}

// ---- the update itself --------------------------------------------------------
// In setup(), straight on the glass: big words, one bar, and nothing that has to be
// cleared before it is drawn again.
void uiUwOta(TFT_eSPI& t, const UwOta::View& v, bool full) {
#if UW_OTA_UI
    using UwOta::Step;
    const int w = t.width(), h = t.height(), z = Theme::large() ? 2 : 1, x0 = 10 * z, bw = w - 2 * x0, by = h * 52 / 100, bh = 18 * z;
    t.setTextFont(1); t.setTextWrap(false);
    auto mid = [&](const char* s, int y, int most, uint16_t c) {
        int k = most; while (k > 1 && (int)strlen(s) * 6 * k > w - 12) k--;
        t.setTextSize(k); t.setTextColor(c, Theme::BG); t.setCursor((w - (int)strlen(s) * 6 * k) / 2, y); t.print(s);
    };
    if (full) {
        t.fillRect(0, 0, w, h, Theme::BG);
        mid("UBERWATCH UPDATE", 14 * z, 2 * z, Theme::RED);
        static const char* const HEAD[] = { "JOINING YOUR WIFI", "LOOKING FOR IT", "DOWNLOADING", "CHECKING IT", "INSTALLED", "ALREADY UP TO DATE", "NOT UPDATED" };
        mid(HEAD[(uint8_t)v.step], h * 30 / 100, 2 * z, v.step == Step::STOPPED ? Theme::AMBER : Theme::WHITE);
        char sub[48] = "";
        switch (v.step) {
            case Step::JOINING:   snprintf(sub, sizeof sub, "This can take a moment"); break;
            case Step::LOOKING:   snprintf(sub, sizeof sub, "Asking the update page"); break;
            case Step::NEWEST:    snprintf(sub, sizeof sub, "%.24s is the newest", v.version); break;
            case Step::STOPPED:   snprintf(sub, sizeof sub, "%.46s", v.why); break;
            case Step::INSTALLED: snprintf(sub, sizeof sub, "Restarting into %.24s", v.version); break;
            default:              snprintf(sub, sizeof sub, "%.24s", v.version); break;
        }
        mid(sub, h * 30 / 100 + 24 * z, z, Theme::WHITE);
        const bool going = v.step < Step::NEWEST;
        mid(v.step == Step::STOPPED ? "Nothing was changed. Starting as usual" : v.step == Step::INSTALLED ? "Leave it on for 30 seconds after" : going ? "Keep it plugged in" : "Starting as usual",
            h - 22 * z, z, Theme::AMBER);
        if (v.step >= Step::DOWNLOADING && v.step <= Step::INSTALLED) t.drawRect(x0, by, bw, bh, Theme::RED);
    }
    if (v.step >= Step::DOWNLOADING && v.step <= Step::INSTALLED) {
        const int f = (bw - 6) * v.percent / 100;
        t.fillRect(x0 + 3, by + 3, f, bh - 6, Theme::RED);
        t.fillRect(x0 + 3 + f, by + 3, bw - 6 - f, bh - 6, Theme::BG);
        char p[8]; snprintf(p, sizeof p, "%3u%%", (unsigned)v.percent);
        mid(p, by + bh + 8 * z, 2 * z, Theme::WHITE);
    }
    t.setTextSize(1);
#else
    (void)t; (void)v; (void)full;
#endif
}
