// UberWatch -- FIELD GUIDE's words. See guide.h. Every line has to hold up when
// read by somebody standing next to the thing: docs/DETECTIONS.md is the source
// for how sure. Kept under 150 letters each (test/guide_test.cpp).
#include "guide.h"
#include "plain_words.h"

namespace Guide {
using T = DetectionType;

const Entry ENTRIES[] = {
    { T::UNKNOWN, false, {
        "SURE, LIKELY or MAYBE. A MAYBE is often just a gadget with the same chip.",
        "VERY CLOSE, NEAR or FAR, from its signal. Walls and pockets make things look farther.",
        "The same one, heard at three or more of your stops. Take that one seriously.",
        "HUNT walks you to it. INFO tells you more. SNOOZE or IGNORE keeps it quiet." } },
    // police and plate cameras
    { T::AXON, false, {
        "A camera worn by police, or the gear around it: holster sensors, docks and in-car video.",
        "On a vest, chest high, or in a patrol car.",
        "Trust it when it says SURE. It means police gear is near, not that a camera is pointed at you.",
        "Nothing to fix. Assume you may be on camera." } },
    { T::FLOCK, false, {
        "A roadside camera that photographs every passing car and its plate. Police can search what it saw.",
        "On a pole by the road, often with a solar panel.",
        "SURE is Flock's own radio. MAYBE is a chip they use, and so do plenty of other gadgets.",
        "Look for the pole to confirm it." } },
    { T::ALPR, false, {
        "A plate reader from another maker. It logs every plate that passes.",
        "On a patrol car, a trailer or a pole, and in parking lots.",
        "Usually a good guess. Some of these makers build police radios too.",
        "Look around for a camera aimed at traffic." } },
    { T::RAVEN, false, {
        "It listens for gunshots and tells police where they came from. It is always listening.",
        "High on a street light or a roof.",
        "A good guess, not yet checked against a real one. Many use the phone network instead, and are never heard here.",
        "Nothing to do. It stays where it is." } },
    // cameras and microphones
    { T::CAMERA, false, {
        "A WiFi or Bluetooth camera: security cameras, dashcams and cheap hidden ones.",
        "Shelves, clocks, smoke alarms and outlets. On the road it is often a dashcam.",
        "SURE is a camera maker's radio, MAYBE a shared chip. Off or wired ones are never heard.",
        "In a rental? Run MODE > ROOM CHECK, then HUNT what it finds." } },
    { T::RING, false, {
        "Amazon's video doorbells and cameras.",
        "By front doors, over garages and in windows.",
        "SURE is Ring's own radio. Anything less can be another Amazon device, like an Echo.",
        "It can record people passing by. Police can ask its owner for clips." } },
    { T::META, false, {
        "Glasses with a camera and microphones, like Ray-Ban Meta and Snap Spectacles.",
        "On somebody's face. Most have a small light on the frame while they record.",
        "A good guess. A VR headset can send much the same signal.",
        "Ask if they are recording, or move away." } },
    { T::LISTENER, false, {
        "A smart speaker, with microphones that wait for a wake word.",
        "Kitchens, bedrooms and hotel rooms.",
        "Sonos is known well. A HomePod shows when someone talks to Siri, and an Echo or Google speaker only during setup.",
        "In a rental, ask about it or unplug it. This one starts off: turn it on in WHAT TO DETECT." } },
    { T::LISTENER, true, {
        "A small voice recorder that also writes down what was said.",
        "On the back of a phone, on a table, or worn as a pin.",
        "Only the PLAUD brand is known so far. A plain recorder with no radio is never heard.",
        "Ask if you are being recorded." } },
    // trackers
    { T::AIRTAG, false, {
        "Apple's coin-sized tracker, and others that use its Find My network.",
        "Bags, coat linings, car seats and bumpers.",
        "Known well. Nearly all are on somebody's own keys or luggage.",
        "With you everywhere? HUNT it and check your bags and car. If you feel unsafe, call the police before you move it." } },
    { T::SAMSUNG_TAG, false, {
        "Samsung's SmartTag, a tracker for keys and bags.",
        "The same places as an AirTag: bags, coats and cars.",
        "Known well: the signal is Samsung's alone.",
        "Not yours, and with you everywhere? HUNT it and check your bags and car." } },
    { T::GOOGLE_TAG, false, {
        "A tracker on Google's Find Hub: Chipolo, Pebblebee, Moto Tag and others.",
        "The same places as an AirTag: bags, coats and cars.",
        "A good match on Google's own tracker signal.",
        "Not yours, and with you everywhere? HUNT it and check your bags and car." } },
    { T::TILE, false, {
        "A Tile, one of the first trackers for keys and bags.",
        "The same places as an AirTag: bags, coats and cars.",
        "Known well: the signal is Tile's alone.",
        "Not yours, and with you everywhere? HUNT it and check your bags and car." } },
    { T::PHONE, false, {
        "A phone, computer or earbuds that its owner can find on a map.",
        "In nearly every pocket around you.",
        "Almost always somebody's own. They change address every 15 minutes or so, so one can look like many.",
        "Still hearing one when you are alone? Check your bags and car." } },
    // attacks and crime
    { T::SKIMMER, false, {
        "The cheap Bluetooth chip found in hidden card stealers.",
        "Gas pumps and ATMs, behind the card slot.",
        "The chip is certain, the crime is not. Hobby projects and some printers use it too.",
        "At a pump or an ATM? Pay inside or go somewhere else, and tell the clerk." } },
    { T::DEAUTH, false, {
        "Somebody is knocking devices off WiFi. This is an attack, not a device.",
        "Anyone in range, often with a pocket gadget.",
        "A good guess. It takes a flood, not one stray signal, but a few office networks do this on purpose.",
        "If your WiFi drops, do not join one you don't know. Use phone data." } },
    { T::EVILTWIN, false, {
        "Two networks with one name: one locked, one open. The open one may be a trap.",
        "Airports, hotels and cafes.",
        "Known well. A real network does not disagree with itself about its password.",
        "Do not join the open one. Use phone data." } },
    { T::HACKER, false, {
        "A tool for testing radios: a Flipper Zero, a WiFi Pineapple, a Pwnagotchi and others.",
        "A pocket or a backpack.",
        "Most are known by a name they send, which can be changed. Most owners are hobbyists.",
        "Odd popups, or WiFi dropping? Turn Bluetooth or WiFi off for a while." } },
    // the rest
    { T::DRONE, false, {
        "A drone sending the ID that US rules ask of most drones. It can include where the pilot is.",
        "Listen first, then look up.",
        "A good match. Small or old drones may send nothing, so silence does not mean there is none.",
        "Leave it alone: it counts as an aircraft. INFO on its card shows what it sent." } },
    { T::IBEACON, false, {
        "A small beacon in shops, stadiums and airports that tells apps where you are.",
        "On walls and shelves, and under counters.",
        "Known well. It cannot track you by itself: only an app on your phone can use it.",
        "Check which apps may use your location. This one starts off, because there are so many." } },
#if SQUACH_LORA
    { T::LORAWAN, false, {
        "A long-range network for water meters, parking sensors and the like.",
        "Rooftops and street cabinets.",
        "It names who runs the network, not the device. What is sent stays private.",
        "Nothing to do." } },
#endif
};
const uint8_t COUNT = sizeof(ENTRIES) / sizeof(ENTRIES[0]);

const char* const* heads(const Entry& e) {
    static const char* const H[PARTS] = { "WHAT IT IS", "WHERE TO LOOK", "HOW SURE", "WHAT TO DO" };
    static const char* const A[PARTS] = { "HOW SURE", "HOW CLOSE", "FOLLOWING YOU", "WHAT TO DO" };
    return e.type == T::UNKNOWN ? A : H;
}
const char* title(const Entry& e, bool brief) {
    if (e.type == T::UNKNOWN) return brief ? "ALERTS" : "READING AN ALERT";
    if (e.recorder)           return brief ? "RECORDER" : "VOICE RECORDER";
    return brief ? Plain::shortName(e.type) : Plain::name(e.type);
}
}  // namespace Guide
