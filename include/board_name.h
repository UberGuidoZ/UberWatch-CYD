// UberWatch -- what this board is called: on UberMesh, on LoRa when no
// LoRa name is set, and on the SQUAD screens of whoever hears it.
//
// Until somebody types one the board is "UBER-" and the end of its own address,
// so two of them side by side already tell apart.
#pragma once
#include <stdint.h>

namespace BoardName {
static const uint8_t MAX = 12;        // SquachMesh's name field
const char* get();                    // the typed name, or UBER-xxxx; never empty
const char* custom();                 // the typed name, or nullptr
void        set(const char* n);       // nullptr or "" goes back to UBER-xxxx; saved
// Stock SquachWatch boards that were never named send an index into this list
// instead of a name. The order is the radio's: do not change it.
const char* stockName(uint8_t idx);
// How many times this board has started. noteBoot() once a start.
uint32_t    boots();
void        noteBoot();
}
