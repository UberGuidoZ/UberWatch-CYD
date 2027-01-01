// UberWatch -- the main screen.
//
// What the board is hearing, as a summary (Serious::home) or as the live log
// (ui_terminal.inc), under the title bar and over the three buttons.
#include "ui_clear.h"
#include "clock.h"
#include "detection.h"
#include "draw_band.h"
#include "frame_prof.h"
#include "ignore_list.h"
#include "meshtalk.h"
#include "my_alerts.h"
#include "security.h"
#include "serious.h"
#include "settings.h"
#include "theme.h"
#include "gps_find.h"
#if defined(CYD_GPS)
#include "gnss.h"       // the GPS label in the top bar
#include "wardrive.h"   // the Cardputer's wardrive tag in the same spot
#endif
#include <Arduino.h>

// ---- the squad line ----------------------------------------------------------
// The home screen's SQUAD line is a button while UberMesh is on: it
// opens the message screen when something is unread, the SQUAD screen
// otherwise. Serious::home() draws it and says where.
static int16_t s_sqX = 0, s_sqY = 0, s_sqW = 0, s_sqH = 0;
void uiClearSquadBox(int x, int y, int w, int h) { s_sqX = (int16_t)x; s_sqY = (int16_t)y; s_sqW = (int16_t)w; s_sqH = (int16_t)h; }
static bool squadLineAt(int x, int y) {
    return s_sqW > 0 && x >= s_sqX && x < s_sqX + s_sqW && y >= s_sqY - 6 && y < s_sqY + s_sqH + 6;
}
bool uiClearMessageHit(int x, int y) { return squadLineAt(x, y) && MeshTalk::ready() && MeshTalk::inbox().unread; }
bool uiClearSquadHit(int x, int y)   { return squadLineAt(x, y) && !uiClearMessageHit(x, y); }

// ---- the battery -------------------------------------------------------------
static BatterySource s_battSrc = nullptr;
void uiClearSetBatterySource(BatterySource fn) { s_battSrc = fn; }
bool uiClearHasBattery() { return s_battSrc != nullptr; }
bool uiClearBatteryNow(uint8_t& pct, bool& charging) { return s_battSrc && s_battSrc(pct, charging); }

// The battery as last read: once a second at most. False with no cell to show.
static bool battRead(uint32_t now, uint8_t& pctOut, bool& chgOut) {
    if (!s_battSrc) return false;
    static uint32_t at = 0;
    static bool     has = false, chg = false;
    static uint8_t  pct = 0;
    if (!at || now - at >= 1000) {
        at = now ? now : 1;
        has = s_battSrc(pct, chg);
        if (pct > 100) pct = 100;
    }
    pctOut = pct; chgOut = chg;
    return has;
}

// Where the WATCH pill's free span must end: left of the watch's corner clock
// or the GPS label, whichever this board draws up there. -1 with neither.
static int16_t s_cornerClockPillR = -1;

#if defined(TWATCH_S3)
void twatchGpsBadge(TFT_eSPI& t);   // main.cpp: the GPS counter, top centre, while the GPS is on
#endif
#if SQUACH_LORA && (defined(TWATCH_S3) || defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO))
void twatchLoraBadge(TFT_eSPI& t);  // main.cpp: LORA n NEW, under it, while chats are unread
#endif
#if defined(TWATCH_S3)
static int16_t drawCornerClock(TFT_eSPI& t, int w) {
    if (!Clock::trusted()) return -1;
    char tm[8];
    Clock::formatTime(tm, sizeof tm, !Settings::clock24Hour());
    t.setTextSize(2);
    const int icons = Theme::titleBarRightIconsX(w);
    const int right = icons - (icons < w ? 2 : 4);
    const int tw = t.textWidth(tm) - 2;   // no spacing column after the last glyph
    const int x = right - tw;
    t.fillRect(x - 3, 0, tw + 6, 20, TFT_BLACK);
    t.setTextColor(Theme::CYAN, TFT_BLACK);
    t.setCursor(x, 3);
    t.print(tm);
    return (int16_t)(x - 3 - 4);
}
#endif
#if defined(CYD_GPS)
// The GPS label, left of the right-hand icons in the top bar: there only
// while the GPS has a fresh fix (or a bench fix typed in on the console), and
// always red, whatever the theme or the rain colour (2026-10-18). Drawn
// straight after the background like the watch's corner clock. Returns where
// the WATCH pill's free span must end, or -1.
static const int GPS_LABEL_W_PLAIN = 22;
#if defined(CARDPUTER_ADV)
// With wardrive on, the label is a wardrive tag: green rows written, amber
// satellites heard while it waits, red when there is no GPS or no card.
// With it off, the label is the one every GPS board has.
static const int GPS_LABEL_W_WD = 52;
static int gpsLabelW() { return Wardrive::enabled() ? GPS_LABEL_W_WD : GPS_LABEL_W_PLAIN; }
static bool gpsLabelShown() { return Wardrive::enabled() || Gnss::fresh(millis()) || Gnss::faked(); }
static void wardriveTag(char* buf, size_t n, uint16_t& col) {
    const uint32_t now = millis();
    const bool talking = Gnss::lastGoodMs() && now - Gnss::lastGoodMs() < 5000;
    const Wardrive::SdState st = Wardrive::sdState(now);
    const uint32_t r = Wardrive::written();
    if (st == Wardrive::SdState::NO_CARD)         { snprintf(buf, n, "NO CARD"); col = Theme::RED; }
    else if (st == Wardrive::SdState::LOW_MEMORY) { snprintf(buf, n, "WD MEM"); col = Theme::RED; }
    else if (!talking)                            { snprintf(buf, n, "NO GPS"); col = Theme::RED; }
    else if (st == Wardrive::SdState::LOGGING) {
        if (r < 10000) snprintf(buf, n, "WD %lu", (unsigned long)r);
        else           snprintf(buf, n, "WD %lu.%luK", (unsigned long)(r / 1000), (unsigned long)(r / 100 % 10));
        col = Theme::GREEN;
    }
    else { snprintf(buf, n, "WD %u SAT", Gnss::sky().heard); col = Theme::AMBER; }
}
#else
static int gpsLabelW() { return GPS_LABEL_W_PLAIN; }
static bool gpsLabelShown() { return gpsHere() && (Gnss::fresh(millis()) || Gnss::faked()); }
#endif
static int16_t drawGpsLabel(TFT_eSPI& t, int w) {
    if (!gpsLabelShown()) return -1;
    uint16_t col = 0xF800;          // TFT_RED, not a theme colour
    char txt[12] = "GPS";
#if defined(CARDPUTER_ADV)
    if (Wardrive::enabled()) wardriveTag(txt, sizeof txt, col);
#endif
    const int lw = gpsLabelW();
    const int right = Theme::titleBarRightIconsX(w) - 2;
    const int x = right - lw;
    t.setTextSize(1);
    t.fillRect(x, 0, lw, 20, TFT_BLACK);
    t.setTextColor(col, TFT_BLACK);
    t.setCursor(x + (lw - (t.textWidth(txt) - 1)) / 2, 6);
    t.print(txt);
    return (int16_t)(x - 4);
}
#endif

// ---- the watch/hunt indicator, in the title bar's empty middle ----------------
static bool    s_watchPillOn = false;
static int16_t s_wpX = 0, s_wpY = 0, s_wpW = 0, s_wpH = 0;

// spanR: the right end of the free span. -1 keeps the old fixed reserve for
// the rotate button and the padlock; the watch passes the corner clock's
// left edge instead, which already sits left of both.
static void drawWatchPill(TFT_eSPI& t, int screenW, bool watching, bool hunting, int spanR = -1) {
    // HUNT wins the label when both are set: it is the active, look-at-me mode.
    // The two are independent slots (see DetectionEngine), so both can be on.
    const char* txt = hunting ? "HUNT" : "WATCH";
    const uint16_t accent = hunting ? Theme::AMBER : Theme::CYAN;
    t.setTextSize(1);
    // 16 in a 20px bar: two rows of clearance top and bottom.
    const int bh = 16;
    const int bw = 16 + t.textWidth(txt) + 7;
    // Left edge of the free span, past the gear. The right limit is the rotate
    // icon (28) plus the lock (26) -- reserve both whether or not either is
    // showing, so the pill cannot move when a PIN is set or rotation locked.
    const int spanL = 32;
    if (spanR < 0) spanR = screenW - 54;
    int x = spanL + ((spanR - spanL) - bw) / 2;
    if (x < spanL) x = spanL;
    const int y = (20 - bh) / 2;
    t.fillRoundRect(x, y, bw, bh, 4, Theme::BG);
    t.drawRoundRect(x, y, bw, bh, 4, accent);
    // An eye: open for a passive watch, with a line through it for a hunt.
    t.drawCircle(x + 9, y + bh / 2, 4, accent);
    t.fillCircle(x + 9, y + bh / 2, 1, accent);
    if (hunting) t.drawFastHLine(x + 3, y + bh / 2, 12, accent);
    t.setTextColor(accent, Theme::BG);
    t.setCursor(x + 16, y + (bh - 8) / 2);
    t.print(txt);
    // A finger-sized target: the bar is only 20px tall, so grow downward.
    s_wpX = (int16_t)(x - 4); s_wpY = (int16_t)0;
    s_wpW = (int16_t)(bw + 8); s_wpH = (int16_t)(bh + 14);
    s_watchPillOn = true;
}

bool uiClearWatchPillHit(int x, int y) {
    return s_watchPillOn &&
           x >= s_wpX && x < s_wpX + s_wpW && y >= s_wpY && y < s_wpY + s_wpH;
}

// ---- the kinds, folded into the columns COUNTS shows ---------------------------
static const char* counterLabel(DetectionType t) {
    switch (t) {
        case DetectionType::FLOCK:       return "FLOCK";
        case DetectionType::AXON:        return "AXON";
        // Not just Meta any more -- Snap Spectacles and Luxottica land here too.
        case DetectionType::META:        return "GLASS";
        case DetectionType::SKIMMER:     return "SKIM";
        // AIRTAG doubles as the combined "TRACKER" bucket here -- see
        // counterCount() below. GOOGLE_TAG/TILE/SAMSUNG_TAG keep their
        // own labels everywhere else (LOG screen, colors, vendor
        // names); this is just the compact main-screen row folding all
        // four BLE-tracker types into one column to save space. RING
        // folds into CAM the same way.
        case DetectionType::AIRTAG:      return "TRACKER";
        case DetectionType::DRONE:       return "DRONE";
        case DetectionType::RAVEN:       return "RAV";
        case DetectionType::ALPR:        return "ALPR";
        case DetectionType::CAMERA:      return "CAM";
        case DetectionType::SAMSUNG_TAG: return "STAG";
        case DetectionType::GOOGLE_TAG:  return "GTAG";
        case DetectionType::TILE:        return "TILE";
        case DetectionType::RING:        return "RING";
        // Four letters, like HACK: this row is packed six-across.
        case DetectionType::IBEACON:     return "BCON";
        case DetectionType::DEAUTH:      return "DEAUTH";
        case DetectionType::EVILTWIN:    return "EVIL";
        // Four letters, not "HACKER": this row is packed six-across in
        // landscape and four-across on a 240px portrait panel. EVILTWIN
        // keeps its own label everywhere else -- it just does not get its
        // own column here, because its count is inside this one.
        case DetectionType::HACKER:      return "HACK";
        case DetectionType::LORAWAN:     return "LWAN";
        case DetectionType::MINE:        return "MINE";
        case DetectionType::PHONE:       return "PHONE";
        default:                         return "?";
    }
}

// MY ALERTS takes the twelfth column while its list has anything in it, and
// beacons fold into TRACKER for as long as it does.
static bool mineColumn()   { return MyAlerts::count() > 0; }
static bool beaconFolded() { return mineColumn() && Settings::typeEnabled(DetectionType::IBEACON); }

// Which column a device lands in.
bool uiClearColumnHolds(DetectionType column, DetectionType d) {
    if (d == column) return true;
    switch (column) {
        case DetectionType::AIRTAG:
            return d == DetectionType::GOOGLE_TAG || d == DetectionType::TILE || d == DetectionType::SAMSUNG_TAG || d == DetectionType::PHONE ||
                   (d == DetectionType::IBEACON && beaconFolded());
        case DetectionType::CAMERA: return d == DetectionType::RING || d == DetectionType::LISTENER;
        case DetectionType::HACKER: return d == DetectionType::EVILTWIN;
        default:                    return false;
    }
}

static const DetectionType FIXED_COUNTER_TYPES[] = {
    DetectionType::FLOCK,   DetectionType::AXON,     DetectionType::META,   DetectionType::SKIMMER,
    DetectionType::RAVEN,   DetectionType::AIRTAG,   DetectionType::DRONE,  DetectionType::ALPR,
    DetectionType::CAMERA,  DetectionType::HACKER,   DetectionType::DEAUTH,
};
static const uint8_t FIXED_COUNTER_TYPES_N =
    sizeof(FIXED_COUNTER_TYPES) / sizeof(FIXED_COUNTER_TYPES[0]);
// The twelfth column is beacons, only while the type is switched on (it ships
// off). A board with a LoRa radio has LWAN after the rest.
#if SQUACH_LORA
static const uint8_t LORA_COUNTER_TYPES = 1;
#else
static const uint8_t LORA_COUNTER_TYPES = 0;
#endif
static const uint8_t MAX_COUNTER_TYPES = FIXED_COUNTER_TYPES_N + 1 + LORA_COUNTER_TYPES;
static uint8_t activeCounterTypes(DetectionType* out) {
    uint8_t n = 0;
    for (; n < FIXED_COUNTER_TYPES_N; n++) out[n] = FIXED_COUNTER_TYPES[n];
    if (mineColumn())                                       out[n++] = DetectionType::MINE;
    else if (Settings::typeEnabled(DetectionType::IBEACON)) out[n++] = DetectionType::IBEACON;
#if SQUACH_LORA
    out[n++] = DetectionType::LORAWAN;
#endif
    return n;
}

#include "ui_terminal.inc"

static bool s_fob = false;
void uiClearSetFob(bool on) { s_fob = on; }
// The Cardputer ADV with the EXT screen on: the main view is on the big panel
// and the built-in one lists the counts and the hotkeys.
static bool s_infoOnly = false;
void uiClearInfoOnly(bool on) { s_infoOnly = on; }

void uiClearInit(TFT_eSPI& t) {
    // Not fillScreen(): on a sprite it uses the base class's stale size.
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

static void drawInfoOnly(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, int y, int bottom) {
    unsigned hits = 0;                 // this boot's only: the restored rows were last boot's
    for (uint8_t i = 0; i < eng.logCount(); i++) { const Detection* d = eng.logAt(i); if (d && !d->restored) hits++; }
    t.setTextFont(1); t.setTextSize(1); t.setTextWrap(false);
    t.setTextColor(Theme::AMBER, Theme::BG);
    t.setCursor(6, y); t.print("MAIN VIEW IS ON THE BIG SCREEN"); y += 13;
    char line[48];
    snprintf(line, sizeof line, "Seen this boot: %u   In the log: %u", hits, (unsigned)eng.logCount());
    t.setTextColor(Theme::WHITE, Theme::BG);
    t.setCursor(6, y); t.print(line); y += 13;
#if defined(CARDPUTER_ADV) && defined(CYD_GPS)
    if (Wardrive::enabled()) {
        char st[24];
        Gnss::status(now, st, sizeof st);
        const bool logging = Wardrive::sdState(now) == Wardrive::SdState::LOGGING;
        if (Wardrive::sdState(now) == Wardrive::SdState::NO_CARD) snprintf(st, sizeof st, "NO CARD");
        snprintf(line, sizeof line, "WARDRIVE %s  rows %lu", st, (unsigned long)Wardrive::written());
        t.setTextColor(logging ? Theme::GREEN : Theme::AMBER, Theme::BG);
        t.setCursor(6, y); t.print(line); y += 13;
    }
#else
    (void)now;
#endif
    y += 3;
    static const char* const KEYS[] = {
        "S scan   L log   D desk",
        "E turns the EXT screen off",
        "ESC back   arrows move   ENTER press",
    };
    t.setTextColor(Theme::CYAN, Theme::BG);
    for (const char* k : KEYS) {
        if (y + 8 > bottom) break;
        t.setCursor(6, y); t.print(k); y += 11;
    }
}

void uiClearTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, bool advance, bool scanMenu) {
    (void)advance;
    const int w = t.width(), h = t.height();
    Theme::ButtonBarGeom bar = Theme::computeButtonBar(w, h);
    if (s_fob) bar.y = h + 2;          // no buttons: the rows belong to the view
    const int titleBottom = 16;
    FrameProf::lap(FrameProf::CHROME);
    s_sqW = 0;                         // set again by whichever view draws the line
    if (s_infoOnly) { t.fillRect(0, 0, w, h, Theme::BG); drawInfoOnly(t, now, eng, 24, bar.y - 3); }
    else            uiTerminalDraw(t, now, eng, titleBottom + 2, bar.y - 2);
    FrameProf::lap(FrameProf::BG);
#if defined(TWATCH_S3)
    if (DrawBand::has(0, titleBottom)) s_cornerClockPillR = drawCornerClock(t, w);
    twatchGpsBadge(t);
#if SQUACH_LORA
    twatchLoraBadge(t);
#endif
#endif
#if defined(CYD_GPS)
    if (DrawBand::has(0, titleBottom)) s_cornerClockPillR = drawGpsLabel(t, w);
#endif
#if SQUACH_LORA && (defined(TDECK_PLUS) || defined(WIO_TRACKER_L2_PRO))
    twatchLoraBadge(t);
#endif
    if (DrawBand::has(0, titleBottom) && !s_fob) Theme::drawTitleBar(t, "SCANNING");
    if (DrawBand::has(0, titleBottom)) {
        const bool watching = eng.watching();
        const bool hunting  = eng.huntKind() != DetectionEngine::WatchKind::NONE;
        s_watchPillOn = false;
        if (watching || hunting) drawWatchPill(t, w, watching, hunting, s_cornerClockPillR);
    }
    if (DrawBand::has(bar.y, bar.y + bar.h) && !s_fob)
        Theme::drawButtonBar(t, ButtonId::NONE, scanMenu ? Theme::ButtonBarMode::SCAN_PICKER : Theme::ButtonBarMode::MAIN);
    FrameProf::lap(FrameProf::CHROME);
}
