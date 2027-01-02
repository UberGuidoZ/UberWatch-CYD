// UberWatch -- ROOM CHECK's screen: the words first, then two minutes of
// counting, then what was heard. Drawn by Serious::room() (ui_serious.cpp).
#include "ui_room.h"
#include "room_check.h"
#include "serious.h"
#include "theme.h"
#include <Arduino.h>

using RoomCheck::Phase;
static uint8_t s_page = 0, s_pages = 1;
static Phase    s_was = Phase::CLOSED;
static uint32_t s_wasAt = 0;                 // when this part of it came up
static int     s_top = 0, s_rowH = 0, s_rows = 0;     // the list, as last drawn

static uint8_t buttons(TFT_eSPI& t, Serious::Box out[3], RoomHit act[3], const char* word[3], char more[12]) {
    const Theme::ButtonBarGeom g = Theme::computeButtonBar(t.width(), t.height());
    uint8_t n = 0;
    switch (RoomCheck::phase()) {
        case Phase::READY:   act[0] = RoomHit::BACK; word[0] = "BACK";   act[1] = RoomHit::START;  word[1] = "START";  n = 2; break;
        case Phase::RUNNING: act[0] = RoomHit::BACK; word[0] = "CANCEL"; act[1] = RoomHit::FINISH; word[1] = "FINISH"; n = 2; break;
        default:             act[0] = RoomHit::BACK; word[0] = "BACK";   act[1] = RoomHit::START;  word[1] = "AGAIN";  n = 2;
            if (s_pages > 1) { snprintf(more, 12, "%u/%u >", s_page + 1u, (unsigned)s_pages); act[2] = RoomHit::MORE; word[2] = more; n = 3; }
    }
    const int w = t.width(), bw = (w - 4 * (n + 1)) / n;
    for (uint8_t i = 0; i < n; i++) out[i] = { 4 + i * (bw + 4), g.y, bw, g.h };
    return n;
}

void uiRoomInit() { s_page = 0; s_pages = 1; }
void uiRoomMore() { s_page = (uint8_t)((s_page + 1) % (s_pages ? s_pages : 1)); }

void uiRoomTick(TFT_eSPI& t, uint32_t now) {
    if (RoomCheck::phase() != s_was) { s_was = RoomCheck::phase(); s_wasAt = millis(); }
    Serious::Box b[3]; RoomHit a[3]; const char* s[3]; char more[12];
    const int bottom = Theme::computeButtonBar(t.width(), t.height()).y - 4;
    const Serious::Room r = Serious::room(t, now, 22, bottom, s_page);
    s_top = r.top; s_rowH = r.rowH; s_rows = r.rows; s_pages = r.pages;
    if (s_page >= s_pages) s_page = 0;
    const uint8_t n = buttons(t, b, a, s, more);
    for (uint8_t i = 0; i < n; i++) Serious::button(t, b[i].x, b[i].y, b[i].w, b[i].h, s[i], a[i] == RoomHit::START && RoomCheck::phase() == Phase::READY);
    Theme::drawTitleBar(t, "");
}

RoomHit uiRoomHit(TFT_eSPI& t, int x, int y, int* row) {
    // The list came up under a finger on its way to FINISH: AGAIN is there now.
    if (RoomCheck::phase() == Phase::DONE && (s_was != Phase::DONE || millis() - s_wasAt < 700)) return RoomHit::NONE;
    Serious::Box b[3]; RoomHit a[3]; const char* s[3]; char more[12];
    const uint8_t n = buttons(t, b, a, s, more);
    for (uint8_t i = 0; i < n; i++) if (x >= b[i].x - 2 && x <= b[i].x + b[i].w + 2 && y >= b[i].y - 2) return a[i];
    if (RoomCheck::phase() == Phase::DONE && s_rowH && y >= s_top && y < s_top + s_rows * s_rowH) {
        const int i = s_page * s_rows + (y - s_top) / s_rowH;
        if (i < RoomCheck::count()) { if (row) *row = i; return RoomHit::ROW; }
    }
    return RoomHit::NONE;
}
