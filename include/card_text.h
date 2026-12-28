// SquachWatch-CYD -- the police card's lettering, in panel pixels.
//
// The 5x7 font, cut at a comma or between words when it will not fit, and the
// same font big and bold, like the rest of UberWatch.
#pragma once
#include <TFT_eSPI.h>

namespace CardText {
// The small font at size z. Returns where it ends.
int  small(TFT_eSPI& t, int x, int y, const char* s, uint16_t c, int z, int maxW = 10000);
int  smallW(const char* s, int z);
// Big: `cap` is the height it is given, and it sits in the middle of that when
// the words need a smaller size to fit `maxW`. `at` 0 left, 1 centred, 2 right.
// Returns `cap`.
int  big(TFT_eSPI& t, int x, int y, const char* s, int cap, int maxW, uint16_t c, int at = 0, int outline = 0, uint16_t oc = 0);
}  // namespace CardText
