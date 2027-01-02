// UberWatch -- ROOM CHECK: two minutes of walking round a room, and then a list
// of the cameras, microphones and trackers heard in it, strongest first.
//
// Only the bookkeeping is here, and nothing in it touches a radio or a screen
// (test/room_check_test.cpp). Detection runs as it always does; main.cpp hands
// this the log's rows, and has the kinds in MASK listened for while a check
// runs, whatever WHAT TO DETECT says. The pictures are Serious::room().
#pragma once
#include <stdint.h>
#include "state.h"

namespace RoomCheck {

static const uint32_t RUN_MS = 120000;
static const uint8_t  CAP    = 24;            // the strongest this many are kept

enum class Phase : uint8_t { CLOSED, READY, RUNNING, DONE };
enum Kind : uint8_t { CAMERAS, MICS, TRACKERS, KINDS };

struct Item {
    uint8_t       mac[6];
    DetectionType type;
    int8_t        peak;       // the strongest it was: about as near as you got
    uint8_t       channel;    // 0 is Bluetooth, as in the log
    uint8_t       owner;      // OWNER_*, trackers only
    Confidence    conf;
    const char*   vendor;
    uint32_t      firstSeen;  // the log row's: a tag that changes its address keeps its row
    char          name[20];
};

constexpr uint32_t typeBit(DetectionType t) { return 1u << (uint8_t)t; }
constexpr uint32_t CAMERA_BITS  = typeBit(DetectionType::CAMERA) | typeBit(DetectionType::RING) | typeBit(DetectionType::META);
constexpr uint32_t MIC_BITS     = typeBit(DetectionType::LISTENER);
constexpr uint32_t TRACKER_BITS = typeBit(DetectionType::AIRTAG) | typeBit(DetectionType::SAMSUNG_TAG) | typeBit(DetectionType::GOOGLE_TAG) | typeBit(DetectionType::TILE);
constexpr uint32_t MASK         = CAMERA_BITS | MIC_BITS | TRACKER_BITS;
Kind kindOf(DetectionType t);                 // KINDS for anything not in MASK

bool  open();                                 // READY. False when there is no memory for the list
// `wifi` and `ble`: how many frames and adverts the radios have handed over so
// far. One that hands over none during a check has checked nothing, and the
// result says so instead of calling the room clean.
void  start(uint32_t now, uint32_t wifi, uint32_t ble);
void  look(const Detection& d);               // a row of the log; ignored unless heard since start()
void  tick(uint32_t now, uint32_t wifi, uint32_t ble);   // ends it on time
void  finish();                               // now, with what there is
void  close();

Phase    phase();
uint32_t leftMs(uint32_t now);
uint8_t  count();
const Item& at(uint8_t i);                    // strongest first once DONE
uint8_t  count(Kind k);
int      best(Kind k);                        // dBm, or -127 for none
uint8_t  dropped();                           // weaker ones there was no room for
bool     wifiDeaf();
bool     bleDeaf();

}  // namespace RoomCheck
