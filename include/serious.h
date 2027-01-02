// UberWatch -- the instrument: the startup, home, alert, HUNT, LOG and desk
// screens, and the colours and buttons every other screen takes.
//
// These are pictures over the touch code, which lives with each screen.
// Everything here is drawn in colours an 8-bit frame holds exactly.
#pragma once
#include <stdint.h>
#include "state.h"
#include "settings.h"
#include "alert_card.h"
#include "info_card.h"
class TFT_eSPI;
class DetectionEngine;

namespace Serious {
struct Box { int x, y, w, h; };
struct Hunt { const char* label; bool redacted, swap; int swapRssi; bool caught; Box back, stop; };
void palette();                              // Theme's colours, the instrument's
void button(TFT_eSPI& t, int x, int y, int w, int h, const char* label, bool pressed);
void boot(TFT_eSPI& t, uint32_t now, uint32_t startedAt);
void home(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, const uint8_t* air, uint8_t head, int top, int bottom);
void logTop(TFT_eSPI& t, const DetectionEngine& eng, int top);   // the live log's title: how many are here, or following
void logColors(uint16_t out[9]);             // TERMINAL MODE's nine (TmTheme's order), in these
void alert(TFT_eSPI& t, const AlertCard::Card& c, const Detection& d, const Box* btn, const Box* chips, Box queue);
void hunt(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng, const Hunt& h, int top, int bottom);
struct Room { int top, rowH, rows; uint8_t pages; };
Room room(TFT_eSPI& t, uint32_t now, int top, int bottom, uint8_t page);   // ROOM CHECK, whichever part of it is on; where its rows are
void logRow(TFT_eSPI& t, const Detection& d, int y, int h, int w);
uint8_t info(TFT_eSPI& t, const InfoCard::Card& c, uint8_t page, Box out[3]);   // MORE INFO; returns its pages
// FIELD GUIDE: one page of it, n headed parts. Returns how many screens it takes; where BACK, < and > are.
uint8_t guide(TFT_eSPI& t, const char* name, const char* sub, DetectionType pic, const char* const* head, const char* const* text, uint8_t n, uint8_t page, Box out[3]);
void desk(TFT_eSPI& t, const DetectionEngine& eng, int32_t leftMs, bool resting, int bottom);   // leftMs < 0: no timer running
void logEmpty(TFT_eSPI& t, int top, int bottom);
uint16_t look(uint16_t c);                   // a colour as the picked look shows it
void plain(bool on);                         // every colour as it is, for CHECK COLORS; the pushers want relook() after
}
