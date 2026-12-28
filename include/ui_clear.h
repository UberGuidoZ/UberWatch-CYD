// UberWatch -- the main screen
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>
#include "detection.h"

void uiClearInit(TFT_eSPI& t);
// scanMenu: true while the SCAN button's BLE/WIFI picker is open -- swaps the
// bottom bar to Theme::ButtonBarMode::SCAN_PICKER; main.cpp reads the taps.
void uiClearTick(TFT_eSPI& t, uint32_t now, const DetectionEngine& eng,
                  bool advance = true, bool scanMenu = false);
// FOB MODE (StickS3): no title bar and no buttons.
void uiClearSetFob(bool on);
// Cardputer ADV, EXT screen on: the counts and hotkeys instead of the view.
void uiClearInfoOnly(bool on);

// A board with a battery hands over a function that fills in the percent and
// whether it is on the cable, and returns false while no cell is plugged in.
typedef bool (*BatterySource)(uint8_t& pct, bool& charging);
void uiClearSetBatterySource(BatterySource fn);
bool uiClearBatteryNow(uint8_t& pct, bool& charging);   // false on a board with no reading
bool uiClearHasBattery();

// The live log's windows (ui_terminal.inc).
// True while a gesture that started on a window is theirs.
bool uiTerminalTouch(int x, int y, bool valid, bool justDown, uint32_t now);
// Whether a window is under (x, y): the menu's wide tap box gives way to it
// everywhere but on the menu glyph itself.
bool uiTerminalWindowAt(int x, int y);
// The device the log asked to open (its WATCH/HUNT/INFO/IGNORE menu), once.
bool uiTerminalTakeOpen(uint8_t mac[6]);
// The LOG's order without a tap (emulator shots): 0 TIME, 1 KIND, 2 DEVICE, 3 dBm;
// dir 1 is the first tap's order, -1 the flipped one.
void uiTerminalSetSort(uint8_t col, int8_t dir);
// The log's cursor stops for the boards without touch, as boxes.
uint8_t uiTerminalStops(int16_t* rx, int16_t* ry, int16_t* rw, int16_t* rh, uint8_t cap);

// The home screen's SQUAD line: messages when one is unread, else the roster.
void uiClearSquadBox(int x, int y, int w, int h);
bool uiClearMessageHit(int x, int y);
bool uiClearSquadHit(int x, int y);
// The WATCH / HUNT pill in the title bar. Only true while one is drawn.
bool uiClearWatchPillHit(int x, int y);
// Whether a device of type d is counted in that column.
bool uiClearColumnHolds(DetectionType column, DetectionType d);
