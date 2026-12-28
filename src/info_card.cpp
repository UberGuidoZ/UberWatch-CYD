// SquachWatch-CYD — the MORE INFO card. See include/info_card.h.
#include "info_card.h"
#include "theme.h"
#include "settings.h"
#include "serious.h"
#include <Arduino.h>
#include <string.h>

namespace InfoCard {

static Card     s_card;
static uint32_t s_fedAt = 0;
static uint8_t  s_page = 0, s_pages = 1;
static const char* s_lastName = nullptr;

// Where the last draw put the buttons, for the tap.
struct Rect { int16_t x, y, w, h; bool in(int px, int py) const { return w > 0 && px >= x && px < x + w && py >= y && py < y + h; } };
static Rect s_back, s_more, s_got;

void feed(const Card& c, uint32_t now) {
    // A different card, or one opened again after a pause: page one.
    if (c.name != s_lastName || now - s_fedAt > 500) s_page = 0;
    s_lastName = c.name;
    s_card = c;
    s_fedAt = now ? now : 1;
}
bool fresh(uint32_t now) { return s_fedAt && now - s_fedAt < 500; }

// ---- sizes per panel (the studio's picks, mapped onto the board's fonts) ----
// The studio set pixel sizes on a stand-in font; the board has three Bangers
// sizes (SM 22 pt, MD 30, LG 34), the 6x8 GLCD font and the 16 px font 2, so
// each pick lands on the nearest of those.
struct Size {
    Theme::BangersSize name;   // the banner's name
    uint8_t bodyFont, bodyLh;  // description and TIP: GLCD 6x8 (10 px rows) or font 2 (16)
    Theme::BangersSize tile;   // the tiles' numbers
    int8_t  tileH, btnH;
};

// The pill's three states, in colours that read on every banner.
static const uint16_t PILL_C[3] = { 0xFCCD, 0xFE89, 0x37F3 };   // #ff9a6a, #ffd04a, #33ff99
static const char* const PILL_W[3] = { "MAYBE", "LIKELY", "SURE" };

static void font(TFT_eSPI& t, uint8_t f) { t.setTextFont(f); t.setTextSize(1); }



// 32 rows of 80 letters in the shared draw scratch (theme.h, scratchClaim),
// not a 2.5 KB block of the card's own: it is claimed at the top of each
// draw, and the card and the INFO panel are never drawn in one call.
static char (*s_rows)[80] = nullptr;
static const char s_rowsTag = 0;




// The size the skin's body draws at (the panel's), for the thunk below.

void draw(TFT_eSPI& t, int w, int h, uint32_t now) {
    Serious::Box b[3] = {}; s_pages = Serious::info(t, s_card, s_page, b);
    Rect* const r[3] = { &s_back, &s_more, &s_got };
    for (int i = 0; i < 3; i++) *r[i] = { (int16_t)b[i].x, (int16_t)b[i].y, (int16_t)b[i].w, (int16_t)b[i].h };
}



bool buttonCenter(uint8_t i, int& x, int& y) {
    const Rect& r = i == 0 ? s_back : i == 1 ? s_more : s_got;
    if (r.w <= 0) return false;
    x = r.x + r.w / 2; y = r.y + r.h / 2;
    return true;
}

bool tapCloses(int x, int y, int w, int h) {
    (void)w; (void)h;
    static uint32_t last = 0;
    const uint32_t now = millis();
    if (now - last < 250) return false;     // one press, one page
    if (s_more.in(x, y)) { last = now; s_page = (uint8_t)((s_page + 1) % (s_pages ? s_pages : 1)); return false; }
    if (s_back.in(x, y) || s_got.in(x, y)) { last = now; s_page = 0; return true; }
    return false;
}

}  // namespace InfoCard
