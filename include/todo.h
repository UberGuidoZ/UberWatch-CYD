// UberWatch -- WHAT TO DO: three steps for the device that is actually there.
//
// A catch names a kind of device (a DetectionType) and, when the board knows
// it, the very device (a DeviceInfo title: FLIPPER ZERO, HIDDEN CAMERA). The
// steps go by the device first, then by its kind. test/todo_test.cpp fails when
// a new kind arrives without its words.
//
// The steps are advice people may act on: keep them true, short and calm.
#pragma once
#include "state.h"

namespace Todo {
// dev: titles, '|' between them; null for the rest of that kind. fact: one line
// worth knowing about it.
struct Card { DetectionType type; const char* dev; const char* step[3]; const char* fact; };
const Card& card(DetectionType t, const char* title);
const Card& at(uint8_t i);
uint8_t     count();
}
