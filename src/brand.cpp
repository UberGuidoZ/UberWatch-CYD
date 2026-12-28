// UberWatch -- see brand.h.
#include "brand.h"
#include "brand_art.h"
#include "theme.h"
#include <TFT_eSPI.h>

namespace Brand {
static bool inked(int x, int y) {
    if (x < 0 || y < 0 || x >= HOOD_N) return false;
    return y >= HOOD_ROWS || (HOOD[y][x >> 3] & (0x80 >> (x & 7)));
}
void figure(TFT_eSPI& t, int cx, int cy, int size, uint8_t dim) {
    if (size < 12) return;
    const int x0 = cx - size / 2, y0 = cy - size / 2;
    const uint16_t hot = Theme::blend(0xF800, Theme::BG, dim), low = Theme::blend(0xB000, Theme::BG, dim);
    const int ring = size >= 80 ? 2 : 1;
    // Nine looks inside every dot: how much of it is disc, and how much of that
    // is figure. Same-coloured dots go out as one run.
    const int S = size * 3, R2 = S * S, in = S - 6 * (ring + (size >= 60 ? 1 : 0)), I2 = in * in;
    for (int y = 0; y < size; y++) {
        const uint16_t red = y * 2 < size ? hot : Theme::blend(hot, low, (uint16_t)((y * 2 - size) * 256 / size));
        int run = 0; uint16_t runC = 0; bool runOn = false;
        for (int x = 0; x <= size; x++) {
            uint16_t c = 0; bool on = false;
            if (x < size) {
                int disc = 0, lit = 0;
                for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) {
                    const int sx = x * 3 + i, sy = y * 3 + j;
                    const int dx = 2 * sx + 1 - S, dy = 2 * sy + 1 - S, d2 = dx * dx + dy * dy;
                    if (d2 > R2) continue;
                    disc++;
                    if (d2 > I2) { lit += (d2 > (S - 6 * ring) * (S - 6 * ring)) ? 1 : 0; continue; }   // the ring, and the gap inside it
                    if (!inked(sx * HOOD_N / S, sy * HOOD_N / S)) lit++;
                }
                on = disc > 0;
                if (on) c = Theme::blend(Theme::BG, red, (uint16_t)(lit * 256 / 9));
            }
            if (run && (!on || c != runC)) { if (runOn) t.fillRect(x0 + x - run, y0 + y, run, 1, runC); run = 0; }
            if (on) { runC = c; runOn = true; run++; }
        }
    }
}
}  // namespace Brand
