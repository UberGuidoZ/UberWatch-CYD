// SquachWatch-CYD — log screen implementation
#include "ui_log.h"
#include "cold_ram.h"
#include "ui_scroll.h"
#include "clock.h"
#include "serious.h"
#include "theme.h"
#include "privacy.h"
#include "settings.h"
#include "blackbox.h"
#include "detection.h"
#include "log_index.h"
#include "regulars.h"
#include "ignore_list.h"
#include "plain_words.h"
#include <Arduino.h>
#include <string.h>

static int g_scroll = 0;

// ---- where a row comes from ---------------------------------------------
// The first rows are the engine's ring in RAM -- what the board can see, or
// saw a moment ago. Past those, the list carries straight on into the black
// box's sightings in flash, which is the history the ring used to hold
// before it was cut from two hundred rows to sixty-four.
//
// Flash is read a page at a time and held until the page changes, because
// the list is redrawn every frame and a read per row per frame would put the
// cache off for both cores twenty times a second. PAGE is a screenful of
// rows plus room to scroll before it has to read again.
static const uint8_t PAGE = 12;
static COLD_RAM BlackBox::DetRecord s_page[PAGE];
COLD_CLEAR(s_page);
static uint16_t s_pageFrom = 0;
static uint8_t  s_pageGot  = 0;
static bool     s_pageOk   = false;

static void invalidatePage() { s_pageOk = false; }

// ---- one row per device -----------------------------------------------------
// The flash keeps a record every time a device is first seen or comes back,
// today's included, so the same device used to appear as its live row AND a
// grey KEPT copy, and once more per visit on other days. LogIndex keeps the
// newest of each (MAC + type) that the ring does not already show; see
// log_index.h. Rebuilt when the LOG opens and when the ring changes -- a
// device from yesterday seen again today moves to the live rows, and its grey
// copy has to go -- but at most once a second, since a rebuild reads the
// whole flash history and a busy room adds rows several times a second.
// Three seconds, not one: each rebuild is a run of allocations up to 16 KB
// with the radios running, and a grey copy lingering two more seconds costs
// nothing. The index is let go when the LOG closes (uiLogLeave).
static bool     s_indexWanted = true;
static uint8_t  s_sigCount    = 0xFF;
static uint32_t s_sigNewest   = 0;
static uint16_t s_sigKept     = 0;
static uint32_t s_indexAt     = 0;

static void ensureIndex(const DetectionEngine& eng) {
    const uint8_t n = eng.logCount() > 64 ? 64 : eng.logCount();
    const Detection* newest = n ? eng.logAt(0) : nullptr;
    const uint32_t newestKey = newest ? LogIndex::key(newest->mac, (uint8_t)newest->type) : 0;
    const uint16_t kept = BlackBox::detectionsKept();
    const bool cleared = kept < s_sigKept;   // a CLR: positions mean nothing now
    const bool changed = n != s_sigCount || newestKey != s_sigNewest;
    if (!s_indexWanted && !cleared && !changed) return;
    if (!s_indexWanted && !cleared && millis() - s_indexAt < 3000) return;

    uint32_t keys[64];   // the ring's LOG_CAP; logCount() never exceeds it
    for (uint8_t i = 0; i < n; i++) {
        const Detection* d = eng.logAt(i);
        keys[i] = d ? LogIndex::key(d->mac, (uint8_t)d->type) : 0;
    }
    LogIndex::rebuild(keys, n);
    s_indexWanted = false;
    s_sigCount = n;
    s_sigNewest = newestKey;
    s_sigKept = kept;
    s_indexAt = millis();
    invalidatePage();
}

uint16_t uiLogRowCount(const DetectionEngine& eng) {
    ensureIndex(eng);
    return (uint16_t)(eng.logCount() + LogIndex::count());
}

const Detection* uiLogRow(const DetectionEngine& eng, int idx) {
    if (idx < 0) return nullptr;
    if (idx < (int)eng.logCount()) return eng.logAt((uint8_t)idx);

    const uint16_t want = (uint16_t)(idx - eng.logCount());
    if (want >= LogIndex::count()) return nullptr;
    if (!s_pageOk || want < s_pageFrom || want >= (uint16_t)(s_pageFrom + s_pageGot)) {
        uint16_t at[PAGE];
        uint8_t n = 0;
        for (uint16_t r = want; r < LogIndex::count() && n < PAGE; r++) {
            uint16_t p;
            if (!LogIndex::position(r, p)) break;
            at[n++] = p;
        }
        s_pageFrom = want;
        s_pageGot  = (uint8_t)BlackBox::readDetectionsAt(at, n, s_page);
        // Short only if records were worn away mid-list; anything past
        // them would land on the wrong row, so the page ends there.
        s_pageOk   = s_pageGot > 0;
        if (!s_pageOk) return nullptr;
    }
    if (want >= (uint16_t)(s_pageFrom + s_pageGot)) return nullptr;
    const BlackBox::DetRecord& r = s_page[want - s_pageFrom];

    // Built into one row of its own, because everything downstream -- the
    // drawing, the long press, the confirm panel -- speaks Detection.
    static Detection row;
    memset(&row, 0, sizeof row);
    memcpy(row.mac, r.mac, 6);
    row.rssi      = r.rssi;
    row.channel   = r.channel;
    row.type      = r.type < (uint8_t)DetectionType::COUNT ? (DetectionType)r.type
                                                           : DetectionType::UNKNOWN;
    row.conf      = r.conf <= (uint8_t)Confidence::HIGH_CONF ? (Confidence)r.conf
                                                             : Confidence::LOW_CONF;
    row.restored  = 1;
    row.firstSeen = r.epoch;        // a wall-clock second, not a millis() stamp
    row.hits      = r.hits ? r.hits : 1;
    row.prevRssi  = r.rssi;
    memcpy(row.name, r.name, sizeof row.name);
    row.name[sizeof row.name - 1] = '\0';
    // The vendor is a pointer into the signature tables everywhere else, and
    // the text read back from flash has nowhere to live -- so the row keeps
    // the name it was given and leaves the vendor empty, which vendorText()
    // already handles.
    return &row;
}

void uiLogLeave() {
    // The index's position list (up to 4 KB) is only for this screen; it
    // used to stay allocated from the first LOG visit until a restart.
    if (LogIndex::filtering()) LogIndex::release();
    s_indexWanted = true;
}

void uiLogInit(TFT_eSPI& t) {
    g_scroll = 0;
    invalidatePage();
    s_indexWanted = true;
    // fillScreen() relies on TFT_eSPI's base-class width/height, which
    // TFT_eSprite::createSprite() never updates — it leaves stale
    // remnants of whatever screen was drawn before when t is a sprite.
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
}

void uiLogScroll(int delta) {
    invalidatePage();
    g_scroll += delta;
    if (g_scroll < 0) g_scroll = 0;
}

// Row geometry, shared by uiLogTick() (drawing) and uiLogRowAt() (hit
// testing) so the two can never drift apart -- same reasoning as
// ui_rawscan.cpp's rowLayout(): rowH depends on live font metrics, not
// a compile-time constant.
static void rowLayout(TFT_eSPI& t, int bodyTop, int& detailY, int& rowH) {
    // 135 rows: the same two lines, with the name in the small letters.
    t.setTextSize(Theme::compact() ? 1 : 2);
    int nameH = t.fontHeight();
    Theme::bodyFontOn(t);           // the detail line's face (16 rows on the large panels)
    int detailH = t.fontHeight();
    Theme::bodyFontOff(t);
    // Each row is a card now, the same panel Settings draws: two pixels of
    // air above the type label, three below the detail line, and the card's
    // own two-pixel gap under that.
    const int topPad = Theme::compact() ? 2 : 3;
    detailY = topPad + nameH;
    rowH = topPad + nameH + detailH + (Theme::compact() ? 3 : 3 + 2);
    (void)bodyTop;
}

int uiLogRowAt(TFT_eSPI& t, int x, int y, int screenW, int screenH) {
    Theme::ButtonBarGeom bar = Theme::computeButtonBar(screenW, screenH);
    const int bodyTop = 16, bodyBottom = bar.y - 4;
    if (y < bodyTop || y >= bodyBottom) return -1;
    int detailY, rowH;
    rowLayout(t, bodyTop, detailY, rowH);
    return g_scroll + (y - bodyTop) / rowH;
}

void uiLogTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng) {
    int w = t.width();
    int h = t.height();

    Theme::ButtonBarGeom bar = Theme::computeButtonBar(w, h);
    const int bodyTop    = 16;
    const int bodyBottom = bar.y - 4;
    const int bodyH      = bodyBottom - bodyTop;


    Theme::pageGround(t);
    // Title bar
    char title[32];
    snprintf(title, sizeof(title), "LOG  (%u)", (unsigned)uiLogRowCount(eng));
    Theme::drawTitleBar(t, title);
    Theme::titleStrip(t, title);

    const uint16_t count = uiLogRowCount(eng);

    if (count == 0) {
        Serious::logEmpty(t, bodyTop, bodyBottom);
        Theme::drawButtonBar(t, ButtonId::LOG, Theme::ButtonBarMode::LOG);
        return;
    }

    // Row height derived from the actual rendered text heights, not a
    // guessed constant -- the size-2 type label is 16px tall, but the
    // MAC/RSSI/hits line below it used to start at a fixed y+14,
    // running the two lines into each other (confirmed on real
    // hardware: the label's bottom smeared into the MAC line above
    // it).
    // fontHeight() with NO argument -- fontHeight(int) takes a font
    // INDEX (2 means "built-in font #2", not "current font at size
    // 2"), which was silently querying an unrelated font's metrics
    // instead of the GLCD font actually being drawn here.
    t.setTextSize(Theme::compact() ? 1 : 2);
    Theme::bodyFontOn(t);
    Theme::bodyFontOff(t);
    int detailY, rowH;
    rowLayout(t, bodyTop, detailY, rowH);     // the hit test's numbers, exactly

    uiClampScroll(g_scroll, count, bodyH, rowH);
    int y = bodyTop;
    int idx = g_scroll;
    int max = (bodyH / rowH);

    for (int i = 0; i < max && idx < count; i++, idx++) {
        const Detection* d = uiLogRow(eng, idx);
        if (!d) break;
        // The card: Settings' row panel, so the two screens are one family.
        // It also puts a solid ground under the text, which the synthwave
        // sun used to shine through.
        Serious::logRow(t, *d, y, rowH, w);
        y += rowH;
    }
    Theme::bodyFontOff(t);

    // Room left under the last row: say what a tap does.
    if (y + 14 <= bodyBottom && w >= 200) {
        t.setTextSize(1);
        t.setTextColor(Theme::CYAN, Theme::BG);
        const char* tip = "Tap a row to open it";
        t.setCursor((w - t.textWidth(tip)) / 2, y + 5);
        t.print(tip);
    }

    // Scroll position indicator -- reserved 10px on the right edge
    // (the timestamp column above already stops short of the true
    // edge to make room for it) so there's finally a visual hint this
    // list can hold more than what's on screen.
    Theme::drawScrollbar(t, w - 4, bodyTop, bodyH, count, max, g_scroll);

    // Bottom soft buttons
    Theme::drawButtonBar(t, ButtonId::LOG, Theme::ButtonBarMode::LOG);
}
