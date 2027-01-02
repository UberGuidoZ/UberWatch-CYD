// UberWatch -- FIELD GUIDE's screen: the list is a page of cards, like the ones
// behind Settings, and each opens a page drawn by Serious::guide().
#include "ui_guide.h"
#if SQW_GRID
#include "detection.h"
#include "guide.h"
#include "serious.h"
#include "settings.h"
#include "theme.h"
#include <Arduino.h>

static int     s_at = 0, s_open = -1;
static uint8_t s_page = 0, s_pages = 1;
static Serious::Box s_btn[3];
static const DetectionEngine* s_eng = nullptr;

static bool isOff(const Guide::Entry& e) { return e.type != DetectionType::UNKNOWN && !(e.recorder ? Settings::recordersEnabled() : Settings::typeEnabled(e.type)); }
// How many it has caught. Speakers and recorders are counted as one kind, so neither says.
static void caught(const Guide::Entry& e, char* b, size_t n, bool brief) {
    b[0] = 0;
    if (e.type == DetectionType::UNKNOWN) { snprintf(b, n, brief ? "START HERE" : "What the words on a card mean."); return; }
    if (isOff(e)) { snprintf(b, n, brief ? "TURNED OFF" : "Turned off in WHAT TO DETECT."); return; }
    if (e.type == DetectionType::LISTENER) { if (!brief) snprintf(b, n, "Turned on in WHAT TO DETECT."); return; }
    if (!s_eng) return;
    const unsigned long k = s_eng->lifetimeTypeCount(e.type);
    if (!k)         snprintf(b, n, brief ? "NONE YET" : "Not heard one yet.");
    else if (brief) snprintf(b, n, "%lu HEARD", k);
    else            snprintf(b, n, "Heard %lu so far.", k);
}
static void cardGet(uint8_t i, UiCard& c) {
    const Guide::Entry& e = Guide::ENTRIES[i];
    caught(e, c.buf, sizeof c.buf, true);
    c.label = Guide::title(e, true); c.value = c.buf; c.dim = isOff(e);
    c.pic = e.type == DetectionType::UNKNOWN ? DetectionType::COUNT : e.type;
}
void uiGuideInit() { s_at = 0; s_open = -1; }
bool uiGuideReading() { return s_open >= 0; }
void uiGuideOpen(int i) { if (i >= 0 && i < Guide::COUNT) { s_open = i; s_page = 0; s_btn[0] = s_btn[1] = s_btn[2] = { 0, 0, 0, 0 }; } }

void uiGuideTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng) {
    s_eng = &eng;
    if (s_open < 0) { uiCardsPage(t, now, "FIELD GUIDE", Theme::RED, Guide::COUNT, cardGet, s_at); return; }
    const Guide::Entry& e = Guide::ENTRIES[s_open];
    char sub[40]; caught(e, sub, sizeof sub, false);
    s_pages = Serious::guide(t, Guide::title(e, false), sub, e.type, Guide::heads(e), e.text, Guide::PARTS, s_page, s_btn);
    if (s_page >= s_pages) s_page = 0;
}
GuideHit uiGuideHit(int x, int y) {
    for (int i = 0; i < 3; i++) if (s_btn[i].w && x >= s_btn[i].x - 2 && x < s_btn[i].x + s_btn[i].w + 2 && y >= s_btn[i].y - 2) return (GuideHit)(i + 1);
    return GuideHit::NONE;
}
bool uiGuideTap(int x, int y) {
    const GuideHit h = uiGuideHit(x, y);
    if (h == GuideHit::BACK) s_open = -1;
    else if (h == GuideHit::NEXT) { if (s_page + 1 < s_pages) s_page++; else uiGuideOpen((s_open + 1) % Guide::COUNT); }
    else if (h == GuideHit::PREV) { if (s_page) s_page--; else uiGuideOpen((s_open + Guide::COUNT - 1) % Guide::COUNT); }
    return h != GuideHit::NONE;
}
#endif
