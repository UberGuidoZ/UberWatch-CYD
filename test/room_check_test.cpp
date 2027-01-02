// ROOM CHECK's list: what counts, what is kept, and when a clean room is not one.
#include "room_check.h"
#include <stdio.h>
#include <string.h>
static int bad = 0, n = 0;
static void ck(int line, bool ok) { n++; if (!ok) { bad++; printf("  line %d failed\n", line); } }
#define CK(x) ck(__LINE__, x)
using D = DetectionType;
static Detection dev(D t, uint8_t id, int rssi, uint32_t first, uint32_t last) {
    Detection d; memset(&d, 0, sizeof d);
    d.type = t; d.mac[5] = id; d.rssi = (int8_t)rssi; d.firstSeen = first; d.lastSeen = last; d.vendor = "Maker";
    return d;
}
int main() {
    using namespace RoomCheck;
    CK(phase() == Phase::CLOSED); look(dev(D::CAMERA, 1, -50, 5, 5)); CK(count() == 0);
    CK(open()); CK(phase() == Phase::READY);
    start(10000, 100, 200); CK(phase() == Phase::RUNNING); CK(leftMs(10000) == RUN_MS);
    look(dev(D::CAMERA, 1, -70, 5, 9999));   CK(count() == 0);            // not heard since it began
    look(dev(D::FLOCK, 2, -40, 10001, 10001)); CK(count() == 0);          // not a room's kind
    { Detection r = dev(D::CAMERA, 1, -70, 5, 10001); r.restored = 1; look(r); CK(count() == 0); }
    look(dev(D::CAMERA, 1, -70, 5, 10001));  CK(count() == 1);            // known before, still here
    look(dev(D::CAMERA, 1, -52, 5, 10400)); look(dev(D::CAMERA, 1, -80, 5, 10800)); CK(count() == 1); CK(at(0).peak == -52);
    look(dev(D::LISTENER, 3, -60, 10500, 10500)); look(dev(D::AIRTAG, 4, -45, 10600, 10600));
    look(dev(D::AIRTAG, 9, -44, 10600, 10700)); CK(count() == 3); CK(count(TRACKERS) == 1); CK(best(TRACKERS) == -44);   // a new address on the same row
    CK(count(CAMERAS) == 1); CK(count(MICS) == 1);
    tick(10900, 101, 200); CK(!wifiDeaf()); CK(bleDeaf());
    tick(40900, 150, 200); CK(leftMs(40900) == RUN_MS - 900);            // thirty seconds of not listening are owed
    for (uint32_t t = 41000; phase() == Phase::RUNNING && t < 400000; t += 1000) tick(t, 160, 200);
    CK(phase() == Phase::DONE); CK(at(0).type == D::AIRTAG); CK(at(1).type == D::CAMERA); CK(at(2).type == D::LISTENER); CK(bleDeaf());
    look(dev(D::CAMERA, 7, -30, 400000, 400000)); CK(count() == 3);       // over is over
    start(500000, 0, 0); CK(count() == 0);
    for (int i = 0; i < CAP + 6; i++) look(dev(D::TILE, (uint8_t)(i + 1), -90 + i, 500001 + i, 500001 + i));
    CK(count() == CAP); CK(dropped() == 6); tick(500100, 1, 1); finish(); CK(at(0).peak == -90 + CAP + 5); CK(at(CAP - 1).peak == -84); CK(!bleDeaf());
    close(); CK(phase() == Phase::CLOSED); CK(count() == 0); finish(); CK(phase() == Phase::CLOSED);
    printf("room_check_test: %d checks, %d failures\n", n, bad);
    return bad != 0;
}
