// UberWatch -- FIELD GUIDE, from MODE: every kind of thing the board can catch,
// in plain words, for whoever is holding it before one turns up. INFO on a
// card is the longer page about the one that did. The pictures are
// Serious::guide(); the screen is ui_guide.cpp.
#pragma once
#include "state.h"

namespace Guide {
static const uint8_t PARTS = 4;
struct Entry {
    DetectionType type;            // UNKNOWN: the page on reading an alert
    bool          recorder;        // LISTENER's other half, with its own switch
    const char*   text[PARTS];     // what it is, where to look, how sure, what to do
};
extern const Entry   ENTRIES[];
extern const uint8_t COUNT;
const char* const* heads(const Entry& e);   // the four headings over them
const char* title(const Entry& e, bool brief);
}  // namespace Guide
