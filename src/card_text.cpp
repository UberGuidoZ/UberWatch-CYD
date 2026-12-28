// SquachWatch-CYD -- the alert cards' lettering (see card_text.h).
#include "card_text.h"
#include <string.h>
#include <stdio.h>

namespace CardText {
int smallW(const char* s, int z) { return (int)strlen(s) * 6 * z - z; }
int small(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, int z, int maxW) {
    char b[64]; int n = (maxW + z) / (6 * z); if (n < 1) return x; if (n > 63) n = 63;
    if ((int)strlen(s) > n) {   // too long: up to a comma if there is one, else whole words
        int i = n; while (i > n / 3 && s[i] != ',') i--;
        if (i > n / 3) n = i; else for (i = n; i > n / 2; i--) if (s[i] == ' ') { n = i; break; }
    }
    snprintf(b, (size_t)n + 1, "%s", s);
    t.setTextFont(1); t.setTextSize(z); t.setTextWrap(false); t.setTextColor(c); t.setCursor(x, y); t.print(b);
    return x + (int)strlen(b) * 6 * z;
}

// The same face made big: whole sizes only, so its edges stay sharp. The largest
// whose capitals fit `cap` (a row or two over is let by) and whose words fit `maxW`.
static int wide(const char* s, int z) { return smallW(s, z) + 1; }
static int sizeFor(const char* s, int cap, int maxW) {
    int z = (cap + 2) / 7; if (z < 1) z = 1;
    while (z > 1 && wide(s, z) > maxW) z--;
    return z;
}
int big(TFT_eSPI& t, int x, int y, const char* s, int cap, int maxW, uint16_t c, int at, int outline, uint16_t oc) {
    const int z = sizeFor(s, cap, maxW), w = wide(s, z), px = at == 1 ? x - w / 2 : at == 2 ? x - w : x, py = y + (cap - 7 * z) / 2;
    if (outline) for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) if (dx || dy) small(t, px + dx * outline + (dx > 0), py + dy * outline, s, oc, z);
    small(t, px, py, s, c, z); small(t, px + 1, py, s, c, z);      // bold
    return cap;
}
}  // namespace CardText
