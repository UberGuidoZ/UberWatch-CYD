// UberWatch -- FIELD GUIDE's screen, from MODE. See guide.h.
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>
#include "ui_cards.h"
#if SQW_GRID
class DetectionEngine;
enum class GuideHit : uint8_t { NONE, BACK, PREV, NEXT };
void     uiGuideInit();                       // the list, from its first page
void     uiGuideTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng);
bool     uiGuideReading();                    // a page is open, not the list (which is uiCards')
void     uiGuideOpen(int i);
GuideHit uiGuideHit(int x, int y);            // on a page: what is there. Answers without acting
bool     uiGuideTap(int x, int y);            // on a page: does it
#endif
