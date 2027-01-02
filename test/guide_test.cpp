// UberWatch -- FIELD GUIDE's words (src/guide.cpp).
//
// What this guards: a new DetectionType without a page, a part left empty, and
// a text too long for one screen of the 2.8 inch.
#include "test_util.h"
#include "guide.h"
#include <cstring>

int main() {
    using namespace Guide;
    suite("Every kind the board can catch has a page");
    for (uint8_t i = 0; i < CATALOGUE_N; i++) {
        const DetectionType t = catalogueAt(i);
        int n = 0;
        for (uint8_t k = 0; k < COUNT; k++) if (ENTRIES[k].type == t && !ENTRIES[k].recorder) n++;
#if !SQUACH_LORA
        if (t == DetectionType::LORAWAN) { ck("LORAWAN only on a board that hears it", n == 0); continue; }
#endif
        ck(detectionTypeName(t), n == 1);
    }
    ck("the page on reading an alert is first", ENTRIES[0].type == DetectionType::UNKNOWN);

    suite("Every part says something, in letters the font has, and fits");
    bool full = true, ascii = true, fits = true;
    for (uint8_t k = 0; k < COUNT; k++) for (uint8_t p = 0; p < PARTS; p++) {
        const char* s = ENTRIES[k].text[p];
        if (!s || strlen(s) < 10) { full = false; continue; }
        if (strlen(s) > 150) { fits = false; printf("  %s: %s\n", title(ENTRIES[k], true), s); }
        for (const char* c = s; *c; c++) if ((unsigned char)*c < 32 || (unsigned char)*c > 126) ascii = false;
        if (strstr(s, "--")) ascii = false;
    }
    ck("none empty", full);
    ck("plain letters", ascii);
    ck("150 letters at most", fits);
    return report();
}
