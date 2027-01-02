// UberWatch -- the names and the mark. Everything on screen that says whose
// firmware this is comes from here.
#pragma once
#include <stdint.h>
class TFT_eSPI;

#define BRAND_NAME    "UBERWATCH"                       // the product, as drawn
#define BRAND_OWNER   "UBERGUIDOZ"
#define BRAND_TAGLINE "FROM SECURITY TO OBSCURITY"
#define BRAND_CREDIT_A "Based on SquachWatch"
#define BRAND_CREDIT_B "from TalkingSasquach"
#define BRAND_CREDIT  BRAND_CREDIT_A " " BRAND_CREDIT_B
#define BRAND_SITE    "https://uberguidoz.com/"
#define BRAND_REPO    "https://github.com/UberGuidoZ/UberWatch-CYD"
#define BRAND_UPDATER "https://uberguidoz.com/UberWatch-CYD/"   // web/, which writes the ESP32-2432S032C's build only

namespace Brand {
// The hooded figure, black on a red disc, `size` dots across, centred on cx, cy.
// dim: 0 full red ... 255 gone, for one that sits behind other things.
void figure(TFT_eSPI& t, int cx, int cy, int size, uint8_t dim = 0);
}
