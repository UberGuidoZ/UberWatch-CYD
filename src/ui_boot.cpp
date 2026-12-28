// UberWatch -- the start-up screen: whose it is, and what is running.
#include "ui_boot.h"
#include "serious.h"
#include "theme.h"

static uint32_t s_bootAt = 0;

void uiBootInit(TFT_eSPI& t) {
    // Not fillScreen(): on a sprite it uses the base class's stale size.
    t.fillRect(0, 0, t.width(), t.height(), Theme::BG);
    s_bootAt = 0;
}

void uiBootTick(TFT_eSPI& t, uint32_t now) {
    if (!s_bootAt) s_bootAt = now | 1;
    Serious::boot(t, now, s_bootAt);
}

bool uiBootDone(uint32_t startMs, uint32_t holdMs) {
    return (millis() - startMs) >= holdMs;
}
