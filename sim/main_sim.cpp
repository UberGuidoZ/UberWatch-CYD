// SquachWatch-CYD PC emulator — render harness.
//
// Builds the project's real UI code (theme.cpp, squachy.cpp, ui_*.cpp)
// natively and renders a chosen screen to a PNG, so layout and sizing
// work doesn't need a 45-second build + flash + squint-at-the-device
// cycle.
//
//   ./squachsim clear out.png
//   ./squachsim alert out.png --portrait
//   ./squachsim clear out.png --bg 8 --frames 120
//   ./squachsim clear out.png --onboard
//
// What this is NOT: the detection engine behind it is a stand-in with
// no radios (see detection_sim.cpp), so this shows how screens render,
// not whether the real matching logic works.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <TFT_eSPI.h>
#include "theme.h"
#include "board_name.h"
#include "brand.h"
#include "serious.h"
#include "sd_save.h"
#include "settings.h"
#include "detection.h"
#include "detection_info.h"
#include "info_card.h"
#include "ui_clear.h"
#include "ui_log.h"
#include "ui_alert.h"
#include "ui_settings.h"
#include "sim_detections.h"
#include "sim_remote_id.h"
#include "trail.h"
#include "places.h"   // simMakeDetection(), for --alert on a kind the seeds lack
#include "ui_spectrum.h"
#include "spectrum_model.h"
#include "spectrum_sigs.h"
#include "ui_hunt.h"
#include "ui_room.h"
#include "ui_guide.h"
#include "uw_ota.h"
#include "room_check.h"
extern bool g_simHuntFeed;   // detection_sim.cpp
extern float g_simHuntAt, g_simHuntRate;
#include "ui_rawscan.h"
#include "squachmesh.h"
#include "ui_phone.h"
#include "qwerty.h"
#include "ui_meshmenu.h"
#include "regulars.h"
#include "blackbox.h"
#include "ui_meshwarn.h"
#include "ui_meshphrase.h"
#include "ui_meshcompose.h"
#include "meshtalk.h"
#include "meshmsg.h"
#include "meshcrypto.h"
#include "ui_watchalert.h"
#include "ignore_list.h"
#include "ui_colorcheck.h"
#include "ui_diagnostics.h"
#include "gnss.h"
#include "ui_desk.h"
#include "ui_zone.h"
#include "clock.h"
#include "ui_boot.h"
#include "ui_detfilter.h"
#include "ui_power.h"
#include "ui_security.h"
#include "ui_ignorelist.h"
#include "ui_watchlist.h"
#include "ui_notice.h"
#include "ui_busy.h"
#include "ui_battery.h"
#include "ui_light.h"
#include "ui_nudge.h"
#include "ui_squadupdate.h"
#include "ui_squad.h"
#include "ui_invite.h"
#include "ui_update.h"
#include "ui_wifipass.h"
#include "ota_core.h"
#include "ui_wifinets.h"
#include "ui_myalerts.h"
#include "my_alerts.h"
#include "png_writer.h"
#include "touch_cal.h"
#include "ui_lorahome.h"
// HUMAN SENSING's screen, built with SENSE_CYD_APP on its own objects (see the
// Makefile); its header is read with the flag so the calls are declared.
#define SENSE_CYD_APP 1
#include "ui_sensing_cyd.h"
#undef SENSE_CYD_APP
void simSenseBegin(uint32_t now);   // sim/sense_cyd_sim.cpp
void simSenseStep(uint32_t now);
#include "ui_lorasettings.h"
#include "ui_lorachat.h"
#include "lora_channels.h"
#include "lora_sim.h"           // the made-up band the LORA page reads

// A few plausible log entries so screens have something real to draw --
// counters, LOG rows, an ALERT target. Seeded through the engine's own
// public postBle() so it goes through the same pushLog() path the real
// firmware uses.
static void seedDetections(DetectionEngine& eng) {
    struct Seed { DetectionType type; const char* vendor; const char* name; int8_t rssi; uint16_t hits; };
    static const Seed seeds[] = {
        { DetectionType::AIRTAG,  "Apple",   "AirTag",        -42, 7 },
        { DetectionType::FLOCK,   "Flock",   "Flock Safety",  -68, 3 },
        { DetectionType::RING,    "Amazon",  "Ring Doorbell", -55, 2 },
        { DetectionType::META,    "Meta",    "Ray-Ban Meta",  -73, 1 },
        { DetectionType::TILE,    "Tile",    "Tile Mate",     -81, 4 },
        // The name is what the detector writes for a real one: six hex of
        // the proximity UUID, then major.minor.
        { DetectionType::IBEACON, "iBeacon", "B9407F 10.42",  -59, 9 },
        { DetectionType::HACKER,  "Flipper", "Flipper Ozzyx", -49, 6 },
        // Named after the aircraft rather than after a service UUID, which
        // is what the decoder buys. See the Remote ID seed below.
        { DetectionType::DRONE,   "DroneID", "SIMDRONE-0001", -71, 2 },
    };
    uint32_t now = millis();
    for (size_t i = 0; i < sizeof(seeds) / sizeof(seeds[0]); i++) {
        Detection d{};
        for (int b = 0; b < 6; b++) d.mac[b] = (uint8_t)(0x10 * (i + 1) + b);
        d.rssi      = seeds[i].rssi;
        d.channel   = (uint8_t)(1 + i);
        d.type      = seeds[i].type;
        d.conf      = confidenceFor(seeds[i].type);
        d.vendor = seeds[i].vendor;
        snprintf(d.name,   sizeof(d.name),   "%s", seeds[i].name);
        // SQUACHSIM_HACKER=Pwnagotchi (or Pineapple, Deauther, WardriveESP)
        // makes the hacker gadget that one, to check its own picture.
        if (seeds[i].type == DetectionType::HACKER && getenv("SQUACHSIM_HACKER")) {
            d.vendor = getenv("SQUACHSIM_HACKER"); snprintf(d.name, sizeof(d.name), "%s", d.vendor);
        }
        d.firstSeen = now - 30000 - (uint32_t)i * 5000;
        d.lastSeen  = now - (uint32_t)i * 1200;
        d.hits      = seeds[i].hits;
        d.active    = true;
        // Two of them stand in for rows the black box brought back from
        // an earlier boot: faded, with no closer/further arrow.
        d.restored  = (i >= 4) ? 1 : 0;
        d.active    = (i >= 4) ? false : true;
        // The last half minute: one coming closer, one moving off, one holding.
        for (int k = 0; k < Detection::SPARK_N; k++) d.spark[k] = (int8_t)(d.rssi - (k < 9 ? (i % 3 == 0 ? 9 : i % 3 == 1 ? -9 : 1) : 0));
        d.sparkCount = Detection::SPARK_N;
        eng.postBle(d);
        // The Ring is a regular: seen on three days, so the LOG names it.
        if (seeds[i].type == DetectionType::RING)
            for (uint32_t day = 20000; day < 20003; day++) Regulars::noteOnDay(d.mac, d.type, day);
    }

    // Give the drone an actual Remote ID broadcast to have decoded, through
    // the REAL decoder (sim/sim_remote_id.h, shared with the web emulator), so
    // the INFO page the emulator renders shows genuinely decoded values.
    {
        const uint8_t mac[6] = { 0x02, 0xFF, 0xFA, 0xA0, 0x01, 0x5D };
        simDroneRemoteId(eng, mac);
    }
}

// RGB565 -> RGB888, replicating each channel's high bits down into the
// low ones so full-scale stays full-scale (0x1F -> 0xFF, not 0xF8)
// instead of every render coming out slightly dim.
static bool s_ownLook = false;   // SPECTRUM puts the look on itself: it goes straight to the glass
static std::vector<uint8_t> toRgb888(const std::vector<uint16_t>& src) {
    std::vector<uint8_t> out;
    out.reserve(src.size() * 3);
    for (uint16_t v : src) {
        if (!s_ownLook) v = Serious::look(v);   // what the frame push's colour table does on a board
        uint8_t r = (v >> 11) & 0x1F, g = (v >> 5) & 0x3F, b = v & 0x1F;
        out.push_back((uint8_t)((r << 3) | (r >> 2)));
        out.push_back((uint8_t)((g << 2) | (g >> 4)));
        out.push_back((uint8_t)((b << 3) | (b >> 2)));
    }
    return out;
}

// ---- touchcal: the real calibration flow, with a scripted finger ----
// TouchCal::runInteractive() is blocking and reads touch through a
// RawReader, so this hands it one that plays a finger: tap to start, hold
// each of the five targets for a second and a bit, tap the dot a few pixels
// off. The finger's raw numbers come from the compiled-in 2.8" mapping, run
// backwards, so the flow is solving for a map it can actually find.
//
// Frames are filmed on virtual time, one every 66 ms, from inside the reader
// and after every delay() -- the two things the flow ever waits on.
namespace SimCal {
    TFT_eSPI*     t = nullptr;
    int           W = 0, H = 0;
    uint8_t       rot = 1;
    TouchFit::Fit fit;
    FILE*         raw = nullptr;
    int           skip = 0, want = 1, got = 0;
    uint32_t      nextSnap = 0;
    std::vector<uint8_t> lastRgb;
    int           tap = 0;
    bool          down = false;
    uint32_t      phaseStart = 0;

    void snap() {
        while (SimClock::nowMs >= nextSnap && got < skip + want) {
            if (got >= skip) {
                lastRgb = toRgb888(t->pixelsRGB565());
                if (raw) fwrite(lastRgb.data(), 1, lastRgb.size(), raw);
            }
            got++;
            nextSnap += 66;
        }
    }

    // Where tap N lands, on screen: 0 starts, 1-5 are the targets (a pixel
    // or so off, as a finger is), 6 is the check dot, a little off too.
    void tapPos(int n, float& sx, float& sy) {
        if (n == 0) { sx = W * 0.5f; sy = H * 0.4f; return; }
        if (n <= TouchFit::TARGETS) {
            float fx, fy;
            TouchFit::targetFrac(n - 1, fx, fy);
            sx = fx * W + ((n & 1) ? 1.5f : -1.0f);
            sy = fy * H + ((n & 2) ? -1.0f : 1.5f);
            return;
        }
        sx = 0.62f * W + 3; sy = 0.32f * H - 2;
    }

    bool reader(int16_t& a, int16_t& b) {
        snap();
        const uint32_t now = SimClock::nowMs;
        const uint32_t pause = tap == 0 ? 900 : 550;
        const uint32_t hold  = tap == 0 ? 150 : tap > TouchFit::TARGETS ? 350 : 1150;
        if (!down && tap <= TouchFit::TARGETS + 1 && now - phaseStart >= pause) { down = true; phaseStart = now; }
        else if (down && now - phaseStart >= hold) { down = false; phaseStart = now; tap++; }
        if (!down) return false;
        const int w0 = (rot & 1) ? H : W, h0 = (rot & 1) ? W : H;
        float sx, sy, nx, ny, ra = 0, rb = 0;
        tapPos(tap, sx, sy);
        TouchFit::screenToNative(sx, sy, rot, w0, h0, nx, ny);
        TouchFit::toRaw(fit, nx, ny, ra, rb);
        a = (int16_t)lroundf(ra);
        b = (int16_t)lroundf(rb);
        return true;
    }
}

static int renderTouchCal(TFT_eSPI& tft, int W, int H, int skip, int want,
                          const std::string& rawPath, const std::string& outPath) {
    using namespace SimCal;
    SimClock::virtualTime = true;
    SimClock::nowMs = 0;
    t = &tft; SimCal::W = W; SimCal::H = H;
    rot = W > H ? 1 : 0;
    const int w0 = (rot & 1) ? H : W, h0 = (rot & 1) ? W : H;
    fit = TouchFit::fromRanges(200, 3800, 200, 3800, w0, h0);
    SimCal::skip = skip; SimCal::want = want;
    if (!rawPath.empty()) {
        raw = fopen(rawPath.c_str(), "wb");
        if (!raw) { fprintf(stderr, "failed to open %s\n", rawPath.c_str()); return 1; }
    }
    SimClock::onDelay = snap;
    tft.fillScreen(Theme::BG);
    TouchFit::Fit out;
    // SKIP is offered, as it is to every board updating from older firmware.
    TouchCal::runInteractive(tft, reader, rot, &fit, 800, Theme::BG, Theme::WHITE, Theme::CYAN, out);
    while (got < skip + want) { SimClock::nowMs += 66; snap(); }
    SimClock::onDelay = nullptr;
    if (raw) {
        fclose(raw);
        printf("raw %dx%d rgb888 frames=%d -> %s\n", W, H, want, rawPath.c_str());
        return 0;
    }
    if (!PngWriter::write(outPath.c_str(), W, H, lastRgb.data())) return 1;
    printf("rendered 'touchcal' -> %s (%dx%d)\n", outPath.c_str(), W, H);
    return 0;
}

// One fix burst from sim/gps_sample.nmea, for --gps: satellites in view, a
// GGA with a fix and an RMC with the date.
static void gpsFeed(uint32_t nowMs) {
    static const char* const BURST[] = {
        "$GNGSV,1,1,04,02,45,120,24,05,30,210,29,12,60,045,34,15,20,300,39*67",
        "$GNGGA,120000.000,3351.4000,S,15112.9000,E,1,08,1.2,25.3,M,22.1,M,,*6D",
        "$GNRMC,120000.000,A,3351.4000,S,15112.9000,E,0.12,85.3,061026,,,A*6F",
    };
    for (const char* line : BURST) Gnss::sentence(line, nowMs);
}

// SQUACHSIM_LORACH: the channel chip's pick for network `net` (0 Meshtastic,
// 1 MeshCore), set the way a tap leaves it -- by name in the settings store --
// and both picks cleared first, because the NVS shim may remember a run.
static void simLoraPick(uint8_t net) {
    Settings::setLoraTxChan(false, "");
    Settings::setLoraTxChan(true, "");
    if (const char* ch = getenv("SQUACHSIM_LORACH")) Settings::setLoraTxChan(net != 0, ch);
}

// --pose 12, filmed with --sequence: one whole hunt, from the first faint
// reading to FOUND IT!, with a turn in the middle. The tag is on the right.
static void huntFilm(DetectionEngine& engine, uint32_t t) {
    static uint32_t t0 = 0, at = 0, turnAt = 0, len = 0;
    if (!t0) { t0 = t; g_simHuntFeed = false; }
    const float s = (t - t0) / 1000.0f;
    if (s < 1.5f || t - at < 300) return;
    at = t;
    const uint8_t hm[6] = { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66 };
    if (!turnAt && s >= 17) { engine.huntTurn(t); turnAt = t; len = engine.huntMeter().sweep().leftMs(t); }
    static const float K[][2] = { {0,-91}, {4,-88}, {11,-70}, {16,-79}, {26,-79}, {33,-62}, {41,-36}, {99,-34} };
    float v = -91;
    for (int i = 0; i < 7; i++) if (s >= K[i][0] && s < K[i + 1][0]) v = K[i][1] + (K[i + 1][1] - K[i][1]) * (s - K[i][0]) / (K[i + 1][0] - K[i][0]);
    if (turnAt && t - turnAt < len) v = -70.0f - 7.0f * (1 - cosf((t - turnAt) * 6.2831853f / len - 1.5708f));
    engine.checkHuntBle(hm, (int8_t)(v + 2.0f * sinf(t / 210.0f) * sinf(t / 77.0f)));
}

static void usage() {
    fprintf(stderr,
        "usage: squachsim <screen> [out.png] [options]\n"
        "  screens: clear log alert settings detfilter power diary hunt rawscan watchalert colorcheck boot phone meshmenu meshwarn bingo dex touchcal icons lora\n"
        "  lora              the T-Deck's LORA page on a made-up band (sim/lora_sim.cpp), at\n"
        "                    Bluff Creek; render it --size 320x240. --tab 1 opens MESHCORE.\n"
        "                    SQUACHSIM_LORAQUIET=s: no packets for s seconds before the capture\n"
        "                    SQUACHSIM_LORATYPE=TEXT: typed from the capture, then Enter\n"
        "                    SQUACHSIM_LORATX=1: LORA TX on; SQUACHSIM_LORANEW=n: the NEW badge\n"
        "                    SQUACHSIM_LORACH=name: the channel chip picks that channel of the\n"
        "                    open tab's network (Yowie, #sasquatch, RidgeCrew); unset = default\n"
        "  lorachat          the T-Deck's LORA CHATS with its compose line (--size 320x240);\n"
        "                    --tab, SQUACHSIM_LORATYPE, SQUACHSIM_LORATX and SQUACHSIM_LORACH as lora\n"
        "  lorasettings      the T-Deck's LORA SETTINGS page (--size 320x240): --scroll n moves it n rows,\n"
        "                    --tap f:x:y taps it, SQUACHSIM_LORATYPE types into an open edit line\n"
        "                    ('|' is Enter), SQUACHSIM_LORAREST=1 says the radios are resting\n"
        "  dex               --pose N opens entry N\'s card (1-17); 0 is the index\n"
        "  myalerts          MY ALERTS with three patterns (SQUACHSIM_MYALERTS_EMPTY=1: none)\n"
        "  fieldguide        the CRYPTID FIELD GUIDE, nobody found yet; --pet 7 renders it with\n"
        "                    Mothman found (--pet 7 on clear puts him out; --outfit 20/21 his two)\n"
        "  alertkbd          ...and its keyboard, typing a pattern\n"
        "  touchcal          the touch calibration, played by a scripted finger:\n"
        "                    --frames skips that many 66 ms frames, --sequence films\n"
        "  --portrait        render 240x320 instead of 320x240\n"
        "  --size WxH        render at another panel size, e.g. 480x320 for the 3.5in\n"
        "  --qwerty          phone screen: the QWERTY board, not the keypad\n"
        "  --msgs            messages on, with a phrase set\n"
        "  --inbox N         ...and canned line N just arrived from the visitor\n"
        "  --inboxtext TEXT  ...or this typed message did (A-Z 0-9 .,?!'-, up to 48)\n"
        "  --phrase-mode N   phrase screen: 0 show, 1 rolled, 2 picking a word, 3 picking a letter\n"
        "  --bg N            background style 0..9 (see Settings::Background)\n"
        "  --theme N         palette index\n"
        "  --skin N          the alert card's window: 0 TRAIL, 1-11 the skins (alert_skin.h)\n"
        "  --motion N        the alert card's opening: 0 animated, 2 none\n"
        "  SQUACHSIM_BROWSE=1  the alert card as ALERT CARD > STYLE shows it: the browser strip\n"
        "  --plain           a plain desk behind the alert card's window\n"
        "  --alert N         DetectionType the ALERT screen fires on\n"
        "  --first / --night / --lastfree   the ALERT card's banners\n"
        "                    SQUACHSIM_SNOOZE=1: SNOOZE tapped, the four time chips up\n"
        "                    SQUACHSIM_QUEUE=N: N catches waiting, the last arriving 1 s in\n"
        "                    SQUACHSIM_TOAST=\"HEAD|sub\": a toast over CLEAR\n"
        "  --noseed          no detections at all -- CLEAR's idle state\n"
        "  --gps             a fresh GPS fix: CLEAR's GPS label, DIAGNOSTICS' GPS lines,\n"
        "                    the ALERT card's place\n"
        "  --pet N           companion: 0 off, 1 VAPOR SHAGGY, 2 the yeti, 3 C1iPPY, 4 T0@$TY, 5 the ball, 6 MEATY\n"
        "  --peer N          draw a visiting SquachMesh peer in outfit N\n"
        "  --peername NAME   give that visitor a custom name\n"
        "  --crowd N         clear screen: N squad members in range, roaming with ours\n"
        "  --ondesk          desk screen: the squad under the clock (DESK MODE > SQUAD ON DESK)\n"
        "  --tab N           sysprops screen: 0 update, 1 notes, 2 board\n"
        "  --beacons         turn IBEACON on, which gives it a counter column\n"
        "  --from NAME       sysprops screen: heard from that squad member, not the site\n"
        "  --frames N        animation warm-up frames before capture (default 90)\n"
        "  --onboard         let Squachy's first-boot walkthrough run\n"
        "  --sequence N      capture N consecutive frames instead of one\n"
        "  --tap F:X:Y       tap x,y on frame F: Squachy if he is there, else the background\n"
        "  --raw PATH        write raw RGB888 frames to PATH instead of PNGs --\n"
        "                    what the GUI consumes, no encode/decode on either side\n");
}

namespace Squachy { extern uint32_t t3DejaEvery; }

int main(int argc, char** argv) {
    if (argc < 2) { usage(); return 2; }
    std::string screen  = argv[1];
    std::string outPath = (argc > 2 && argv[2][0] != '-') ? argv[2] : "squachsim.png";

    bool portrait = false, onboard = false, showoff = false, qwerty = false;
    // Messages: --msgs switches them on with a phrase set; --inbox N also
    // delivers canned line N from the visitor, through the real receive path.
    bool msgs = false;
    int inboxLine = -1, phraseMode = -1;
    std::string sizeArg;   // --size WxH: render at another panel size
    int confirmRow = -1;   // settings screen: put a confirm panel up
    int scrollBy = 0;      // settings screen: scroll down N rows first
    int bg = -1, themeIdx = -1, frames = 90, sequence = 1, outfitIdx = -1, poseIdx = -1, petIdx = -1;
    int skinIdx = -1, motionIdx = -1; bool plainDesk = false;
    // Background taps to inject during the warm-up, as frame:x:y. Every egg
    // (the lodge, the moon, the gold toaster, the starfield eye, the aquarium
    // shark) is reached through Theme::backgroundTap(), and until this flag
    // none of them could be exercised without a finger on glass.
    struct TapAt { int f, x, y; };
    TapAt taps[6]; int tapN = 0;
    // --info N renders LOG's MORE INFO panel for DetectionType N. The panel
    // is a real layout with real wrapped text and it was previously only
    // reachable on hardware, which is how two of its paragraphs went stale.
    int infoType = -1;
    // --alert N picks WHICH seeded detection the ALERT screen fires on,
    // by DetectionType. Without it the screen always alerted on logAt(0)
    // -- whatever was seeded last -- so every alert frame ever rendered
    // was a DRONE, and the other types' headlines, colours and
    // confidence rows were never looked at.
    int alertType = -1;
    bool alertFirst = false, alertNight = false, alertLastFree = false;
    // --noseed leaves the engine empty. The CLEAR screen has two states
    // now -- the headline only draws when something is actually live --
    // and with detections always seeded the emulator could not render
    // the idle one at all. Same gap --alert filled from the other side.
    bool noSeed = false;
    // --gps: a fresh fix from the sample file's sentences, fed just before
    // each captured frame, so CLEAR, DIAGNOSTICS and ALERT show it.
    bool gps = false;
    // SPIKE: --peer N draws a visiting Squachy in outfit N beside our own,
    // both at SMALL. No radio involved -- the point is to find out whether
    // two of him fit and whether the renderer survives being called twice.
    int peerOutfit = -1;
    // A custom name for the visitor, so the nameplate under his feet shows
    // the thing custom names exist for: a name that travelled here from
    // somebody else's device.
    std::string peerName;
    int crowdN = 0;
    int tabIdx = 0;
    bool beacons = false;
    bool onDesk  = false;
    std::string heardFrom;
    std::string inboxText;
    // --type feeds the payphone a tap sequence: digits are key presses,
    // "." waits past the multi-tap window. Typing is the feature; a screen
    // that only renders proves nothing about it.
    std::string typeSeq;
    std::string rawPath;
    for (int i = 2; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--portrait") portrait = true;
        else if (a == "--qwerty") qwerty = true;
        else if (a == "--msgs") msgs = true;
        else if (a == "--inbox" && i + 1 < argc) inboxLine = atoi(argv[++i]);
        else if (a == "--phrase-mode" && i + 1 < argc) phraseMode = atoi(argv[++i]);
        else if (a == "--onboard") onboard = true;
        else if (a == "--bg" && i + 1 < argc) bg = atoi(argv[++i]);
        else if (a == "--theme" && i + 1 < argc) themeIdx = atoi(argv[++i]);
        else if (a == "--skin" && i + 1 < argc) skinIdx = atoi(argv[++i]);
        else if (a == "--motion" && i + 1 < argc) motionIdx = atoi(argv[++i]);
        else if (a == "--plain") plainDesk = true;
        else if (a == "--outfit" && i + 1 < argc) outfitIdx = atoi(argv[++i]);
        else if (a == "--pet" && i + 1 < argc) petIdx = atoi(argv[++i]);
        else if (a == "--pose" && i + 1 < argc) poseIdx = atoi(argv[++i]);
        else if (a == "--frames" && i + 1 < argc) frames = atoi(argv[++i]);
        else if (a == "--sequence" && i + 1 < argc) sequence = atoi(argv[++i]);
        else if (a == "--raw" && i + 1 < argc) rawPath = argv[++i];
        else if (a == "--showoff") showoff = true;
        else if (a == "--confirm" && i + 1 < argc) confirmRow = atoi(argv[++i]);
        else if (a == "--info" && i + 1 < argc) infoType = atoi(argv[++i]);
        else if (a == "--alert" && i + 1 < argc) alertType = atoi(argv[++i]);
        else if (a == "--first") alertFirst = true;
        else if (a == "--night") alertNight = true;
        else if (a == "--lastfree") alertLastFree = true;
        else if (a == "--noseed") noSeed = true;
        else if (a == "--gps") gps = true;
        else if (a == "--peer" && i + 1 < argc) peerOutfit = atoi(argv[++i]);
        else if (a == "--peername" && i + 1 < argc) peerName = argv[++i];
        else if (a == "--crowd" && i + 1 < argc) crowdN = atoi(argv[++i]);
        else if (a == "--tab" && i + 1 < argc) tabIdx = atoi(argv[++i]);
        else if (a == "--beacons") beacons = true;
        else if (a == "--ondesk") onDesk = true;
        else if (a == "--from" && i + 1 < argc) heardFrom = argv[++i];
        else if (a == "--inboxtext" && i + 1 < argc) inboxText = argv[++i];
        else if (a == "--type" && i + 1 < argc) typeSeq = argv[++i];
        else if (a == "--scroll" && i + 1 < argc) scrollBy = atoi(argv[++i]);
        else if (a == "--tap" && i + 1 < argc && tapN < 6) {
            int tf = 0, tx = 0, ty = 0;
            if (sscanf(argv[++i], "%d:%d:%d", &tf, &tx, &ty) == 3) taps[tapN++] = { tf, tx, ty };
            else fprintf(stderr, "--tap wants frame:x:y" "\n");
        }
        else if (a == "--size" && i + 1 < argc) sizeArg = argv[++i];
    }
    if (sequence < 1) sequence = 1;
    // --size WxH renders at another panel's dimensions. Every screen already
    // composes itself against t.width()/t.height(), so this shows the 3.5"'s
    // 480x320 here -- and catches text running off the end of a row -- without
    // flashing a board and squinting at it.
    int W = portrait ? 240 : 320;
    int H = portrait ? 320 : 240;
    if (!sizeArg.empty()) {
        int sw = 0, sh = 0;
        if (sscanf(sizeArg.c_str(), "%dx%d", &sw, &sh) == 2 && sw > 63 && sh > 63) { W = sw; H = sh; Theme::setCompact(H < 200); Theme::setLarge((W < H ? W : H) >= 320); }
        else { fprintf(stderr, "--size wants WxH, e.g. 480x320" "\n"); return 2; }
    }

    TFT_eSPI tft(W, H);
    tft.init();
    tft.setRotation(portrait ? 0 : 1);

    if (screen == "touchcal") return renderTouchCal(tft, W, H, frames, sequence, rawPath, outPath);

    TFT_eSprite frame(&tft);
    // The firmware calls setColorDepth(8) before createSprite; match it
    // or the preview shows gradients the panel cannot produce.
    frame.setColorDepth(8);
    frame.createSprite(W, H);

    Settings::load();
    Clock::begin();
    Regulars::begin();
    WatchList::begin();
    // Messages go through the real runtime and the real receive path; only
    // the cipher is a stand-in (sim/meshcrypto_sim.cpp). Set, not toggled,
    // because the NVS shim may remember a previous run.
    MeshTalk::begin();
    {
        const bool want = msgs || inboxLine >= 0 || !inboxText.empty();
        if (Settings::messagesOn() != want) Settings::toggleMessages();
        if (want) MeshTalk::setPhrase("GIBSON MOTHMAN PHREAK NESSIE ZEROCOOL");
    }
    if (inboxLine >= 0) {
        const uint8_t from[6] = { 0x24, 0x0A, 0xC4, 0xBF, 0x00, 0x7E };
        uint8_t f[MeshMsg::CANNED_FRAME_LEN];
        const size_t n = MeshMsg::sealCanned(MeshCrypto::impl(), from, 1,
                                             (uint8_t)inboxLine, f, sizeof f);
        MeshTalk::onFrame(from, f, n, peerName.empty() ? "BIGFOOT" : peerName.c_str());
        MeshTalk::tick(millis());
    }
    if (!inboxText.empty()) {
        // Every part, through the same receive path a board's scan feeds.
        const uint8_t from[6] = { 0x24, 0x0A, 0xC4, 0xBF, 0x00, 0x7E };
        const uint8_t total = MeshMsg::textParts(inboxText.c_str());
        if (!total) fprintf(stderr, "--inboxtext: not a message\n");
        for (uint8_t p = 0; p < total; p++) {
            uint8_t f[MeshMsg::TEXT_FRAME_LEN];
            const size_t n = MeshMsg::sealTextPart(MeshCrypto::impl(), from, 10 + p,
                                                   inboxText.c_str(), p, total, f, sizeof f);
            MeshTalk::onFrame(from, f, n, peerName.empty() ? "BIGFOOT" : peerName.c_str());
        }
        MeshTalk::tick(millis());
    }

    if (crowdN > 0) {
        // The same seeding the roster uses: an advert so Mesh knows the look,
        // a HELLO so the board counts them as squad, all heard just now so
        // every one of them is in range.
        if (!Settings::meshDetect()) Settings::cycleMeshDetect();
        if (!Settings::messagesOn()) Settings::toggleMessages();
        MeshTalk::setPhrase("GIBSON MOTHMAN PHREAK NESSIE ZEROCOOL");
        static const char* const NAMES[7] = { "BIGFOOT", nullptr, "YETI", "MOTHMAN", nullptr, "NESSIE", "WENDIGO" };
        uint32_t ctr = 100;
        for (int k = 0; k < crowdN && k < 7; k++) {
            const uint8_t mac[6] = { 0x24, 0x0A, 0xC4, (uint8_t)(k + 1), 0x00, (uint8_t)(k + 1) };
            SquachMesh::Peer p{};
            p.nick = (uint8_t)(3 + k * 2); p.outfit = (uint8_t)(k * 5 + 1); p.shade = (uint8_t)(k % 4);
            if (NAMES[k]) { p.custom = true; snprintf(p.name, sizeof p.name, "%s", NAMES[k]); }
            p.aura = k == 0 && getenv("SQUACHSIM_PEERAURA") != nullptr;   // the first of them, the Legend
            uint8_t ad[SquachMesh::LEN_MAX + 2] = { (uint8_t)(SquachMesh::COMPANY_ID & 0xFF), (uint8_t)(SquachMesh::COMPANY_ID >> 8) };
            const size_t an = SquachMesh::encode(p, ad + 2);
            Mesh::onManufacturerData(ad, an + 2, mac, millis());
            uint8_t f[MeshMsg::FRAME_MAX];
            const uint8_t hv[3] = { 1, 7, 9 };
            const size_t n = MeshMsg::sealHello(MeshCrypto::impl(), mac, ctr++, hv, f, sizeof f);
            MeshTalk::onFrame(mac, f, n, NAMES[k] ? NAMES[k] : "");
        }
        MeshTalk::tick(millis());
    }

    // SQUACHSIM_BATT=54 (or 54c, on the cable): a battery for the lava lamp,
    // the way the CBDs and the watch report theirs. Unset: no battery, as on
    // the CYDs, and the screen is unchanged.
    if (getenv("SQUACHSIM_BATT")) uiClearSetBatterySource([](uint8_t& pct, bool& chg) {
        const char* b = getenv("SQUACHSIM_BATT");
        pct = (uint8_t)atoi(b);
        chg = strchr(b, 'c') != nullptr;
        return true;
    });
    // SQUACHSIM_BATTMIN=140: and this long left (or until full), instead of ten
    // minutes of watching it.
    if (const char* bm = getenv("SQUACHSIM_BATTMIN")) uiBatteryPretend = atoi(bm);
    // SQUACHSIM_PRIVACY=1: PRIVACY MODE on, for shots of the masked screens.
    if (getenv("SQUACHSIM_PRIVACY") && !Settings::privacyMode()) Settings::togglePrivacyMode();
    // A made-up hour of traffic for the home screen's graph.
    { extern void uiTerminalAirSim(int, uint8_t); for (int i = 0; i < 60; i++) uiTerminalAirSim(i, (uint8_t)(14 + i * 13 % 11 + (i > 22 && i < 34 ? 30 + i * 7 % 13 : 0))); }
    // SQUACHSIM_FINGER="x,y": a finger resting there.
    if (const char* fg = getenv("SQUACHSIM_FINGER")) { int fx = -1, fy = -1; if (sscanf(fg, "%d,%d", &fx, &fy) == 2) Theme::setFinger(fx, fy); }
    // SQUACHSIM_LOOK=0..2: UBERGUIDOZ, NIGHT RED, DAYLIGHT. SQUACHSIM_LOG=1: the live log for a home screen.
    { const int want = getenv("SQUACHSIM_LOOK") ? atoi(getenv("SQUACHSIM_LOOK")) % 3 : 0; while (Settings::seriousLook() != want) Settings::stepSeriousLook(); }
    Settings::setSeriousLog(getenv("SQUACHSIM_LOG") != nullptr);
    // SQUACHSIM_TMSORT=3 (or 3-): the terminal LOG sorted by that heading, 0 TIME .. 3 dBm; '-' flips it.
    if (const char* ts = getenv("SQUACHSIM_TMSORT")) uiTerminalSetSort((uint8_t)atoi(ts), strchr(ts, '-') ? -1 : 1);
    // SQUACHSIM_FONTS=mtbs: the FONTS page's four sliders, one digit each for
    // MENUS, TEXT, BUTTONS, BUBBLES -- 0..4 for -2..+2, 2 as built.
    // SQUACHSIM_FONTPREVIEW=k: which kind the page's preview box shows.
    if (const char* fp = getenv("SQUACHSIM_FONTPREVIEW")) uiSettingsSetFontPreview((uint8_t)atoi(fp));
    // SQUACHSIM_FONTFACES=mtbsx: a face per kind, 0 as built, 1 PIXEL, 2 SMOOTH.
    if (const char* ff = getenv("SQUACHSIM_FONTFACES"))
        for (int i = 0; i < (int)Settings::FontKind::COUNT && ff[i]; i++)
            Settings::setFontFace((Settings::FontKind)i, (uint8_t)(ff[i] - '0'));
    if (const char* f = getenv("SQUACHSIM_FONTS"))
        for (int i = 0; i < (int)Settings::FontKind::COUNT && f[i]; i++)
            Settings::setFontStep((Settings::FontKind)i, (uint8_t)(f[i] - '0'));
    // SQUACHSIM_HEADSUP=TYPE|NAME: a squad heads-up arriving, the way
    // main.cpp shows one , e.g. 1|NESSIE for a
    // Flock. The banner is drawn on CLEAR only while this is set.
    static char huSub[40];
    const bool headsUp = getenv("SQUACHSIM_HEADSUP") != nullptr;
    if (headsUp) {
        int ty = 0; char who[16] = "NESSIE";
        sscanf(getenv("SQUACHSIM_HEADSUP"), "%d|%15s", &ty, who);
        const char* what = detectionTypeName((DetectionType)ty);
        snprintf(huSub, sizeof huSub, "%s near %s", what, who);
        Theme::showToast("HEADS-UP", huSub, Theme::AMBER, 8000);
    }
    // SQUACHSIM_POWEROFF=1: the note the Freenove S3 boards show while BOOT
    // is held toward POWER OFF, for the release clip.
    if (getenv("SQUACHSIM_POWEROFF")) Theme::showToast("POWER OFF", "KEEP HOLDING BOOT", Theme::AMBER, 8000);
    // SQUACHSIM_TOAST="HEAD|sub": any toast over CLEAR, for a release clip
    // (the SNOOZED one the alert card leaves behind).
    static char toastHead[24], toastSub[40];
    const bool simToast = getenv("SQUACHSIM_TOAST") != nullptr;
    if (simToast) {
        sscanf(getenv("SQUACHSIM_TOAST"), "%23[^|]|%39[^\n]", toastHead, toastSub);
        Theme::showToast(toastHead, toastSub, Theme::AMBER, 8000);
    }
    // SQUACHSIM_LTBRIGHT=N: the STATUS LIGHT's BRIGHTNESS step, 1..7.
    if (const char* lb = getenv("SQUACHSIM_LTBRIGHT"))
        for (int g = 0; g < 8 && Settings::lightBrightness() != atoi(lb); g++) Settings::cycleLightBrightness();
    // SQUACHSIM_DESKALERT=0|1|2: DESK ALERT as CARD, BIG CARD or FULL SCREEN.
    if (const char* da = getenv("SQUACHSIM_DESKALERT")) {
        const int want = atoi(da);
        for (int g = 0; g < 3; g++) {
            const int now = Settings::deskAlertFull() ? 2 : Settings::deskAlertBig() ? 1 : 0;
            if (now == want) break;
            Settings::cycleDeskAlert();
        }
    }
    // Off by default on the board, so the counter column only exists when
    // somebody has asked for the type.
    if (beacons && !Settings::typeEnabled(DetectionType::IBEACON))
        Settings::toggleType(DetectionType::IBEACON);

    DetectionEngine engine;
    engine.init();
    if (!noSeed) seedDetections(engine);
    // SQUACHSIM_IGNOREALL=1: every seeded device goes on the IGNORE list, for
    // checking that the NEARBY headline leaves ignored devices out while the
    // counters still count them.
    // SQUACHSIM_SNOOZEALL=1 snoozes them instead, for the same check.
    if (getenv("SQUACHSIM_IGNOREALL") || getenv("SQUACHSIM_SNOOZEALL")) {
        IgnoreList::begin();
        const bool snooze = getenv("SQUACHSIM_SNOOZEALL") != nullptr;
        for (uint8_t i = 0; i < engine.logCount(); i++)
            if (const Detection* d = engine.logAt(i)) {
                if (getenv("SQUACHSIM_SNOOZEALL") && getenv("SQUACHSIM_IGNOREALL") && i < 2) { IgnoreList::add(d->mac, d->type); continue; }   // both: some of each
                if (snooze) IgnoreList::snooze(d->mac, i % 3 ? IgnoreList::SnoozeDuration::HOUR_4 : IgnoreList::SnoozeDuration::MIN_30, d->type);
                else        IgnoreList::add(d->mac, d->type);
            }
    }

    // Backgrounds (matrix rain, starfield, aquarium, fire...) and
    // Squachy's idle animation all build state across frames -- a single
    // tick renders a half-empty scene that looks nothing like the real
    // device. Warm up by ticking with advancing time, then capture the
    // last frame.
    const uint32_t STEP_MS = 33;   // ~30fps, close to the device's real loop rate
    uint32_t now = millis();
    // SQUACHSIM_T0 pins the first frame's time as well, so two renders of the
    // same screen are byte-identical: with the wall clock here, a background
    // or a blink lands a few milliseconds apart from run to run, and a
    // comparison meant to prove a change left a board alone is all noise.
    if (const char* t0 = getenv("SQUACHSIM_T0")) now = (uint32_t)strtoul(t0, nullptr, 10);
    // The LORA page's band has a history -- chats from half an hour ago, the
    // last 80 seconds of packets -- and all of it is millis(), which starts at
    // zero here. An hour after boot, unless pinned, so none of it is "before
    // the board was on".
    else if (screen == "lora" || screen == "lorasettings" || screen == "lorachat") now = 3600000u;

    // Virtual time, in the ONE-SHOT renderer too, not just the interactive
    // emulator.
    //
    // This screen is ticked with a synthetic `now` that runs at 33 ms a
    // frame while millis() was still answering with wall-clock -- and the
    // firmware reads both. Anything that stamped a deadline with millis()
    // and was then tested against `now` compared two different clocks that
    // were seconds apart within a few frames: Squachy::say() sets
    // bubbleUntil = millis() + ms, and tick() shows the bubble while
    // now < bubbleUntil, so by frame 100 the host's speech bubble could not
    // render at all here. That is not a rendering difference, it is the
    // emulator disagreeing with the device about what time it is, and it is
    // the sixth fidelity bug found in this shim.
    //
    // Pinning millis() to the frame's own timestamp makes the two clocks the
    // same clock, which is what they are on the device.
    SimClock::virtualTime = true;
    SimClock::nowMs       = now;
    // SQUACHSIM_EPOCH on the home screen: what he says at a given hour.
    if (screen == "clear") if (const char* ep = getenv("SQUACHSIM_EPOCH")) Clock::setEpoch((uint32_t)strtoul(ep, nullptr, 10));

    // The LORA page's compose line, typed: one key every two frames from the
    // capture (SQUACHSIM_LORATYPE), then Enter.
    // SQUACHSIM_LORALOOK: the LoRa page's LOOK (0 FANCY, 1 CALM, 2 PLAIN,
    // 3 CHATS), stepped the way the LOOK row steps it.
    if (const char* lk = getenv("SQUACHSIM_LORALOOK")) {
        for (int i = 0; i < 4 && Settings::loraLook() != (uint8_t)atoi(lk); i++) Settings::cycleLoraLook();
    }
    const char* loraType = (screen == "lora" || screen == "lorasettings" || screen == "lorachat") ? getenv("SQUACHSIM_LORATYPE") : nullptr;
    const bool loraRest = getenv("SQUACHSIM_LORAREST") != nullptr;
    // LORA SETTINGS types from frame 30 of the warm-up, after the --tap that
    // opens an edit line, so the capture shows the line typed.
    // LORA CHATS from frame 10, so the capture shows forty keys of it typed.
    const uint32_t loraTypeAt = now + (uint32_t)(screen == "lorasettings" ? 30 : screen == "lorachat" ? 10 : frames) * STEP_MS;
    size_t loraTyped = 0;
    auto tick = [&](uint32_t t) {
        SimClock::nowMs = t;
        if      (screen == "clear")    { uiClearTick(frame, t, engine, true, false); if (getenv("SQUACHSIM_LISTEN")) uiListenRow(frame, t, t - 2300, t - 200, Theme::computeButtonBar(frame.width(), frame.height()).y - 4);
                                         if (headsUp || simToast || getenv("SQUACHSIM_POWEROFF")) Theme::drawToast(frame, t); }
        else if (screen == "log") {
            uiLogTick(frame, t, engine);
            // --info on this screen: the MORE INFO panel by itself, for the clips.
            if (infoType >= 0)
                Theme::drawInfoPanel(frame, frame.width(), frame.height(), t, detectionTypeName((DetectionType)infoType),
                                     DetectionInfo::explainLive((DetectionType)infoType, engine));
        }
        else if (screen == "alert")    {
            // SQUACHSIM_SNOOZE=1: SNOOZE tapped, its four time chips up.
            // SQUACHSIM_QUEUE=N: N catches waiting behind the card, the last
            // of them arriving a second into the capture.
            if (getenv("SQUACHSIM_SNOOZE")) uiAlertSetSnoozePicking(true);
            if (const char* q = getenv("SQUACHSIM_QUEUE")) {
                static bool queued = false;
                const uint32_t from = now + (uint32_t)frames * STEP_MS;
                if (!queued && t + 1000 >= from) { uiAlertSetQueue((uint8_t)atoi(q)); queued = true; }
            }
            if (const char* q = getenv("SQUACHSIM_CHIP")) uiAlertSetChip(q);
            uiAlertTick(frame, t, engine, false, nullptr, "");
        }
        // The MORE INFO panel over the main screen: SQUACHSIM_INFO_TYPE=<DetectionType
        // number>, and SQUACHSIM_INFO_VENDOR / _NAME pick a device page the way a
        // real row's vendor and name do. For checking the wording renders.
        else if (screen == "info") {
            uiClearTick(frame, t, engine, true, false);
            const DetectionType ty = (DetectionType)(getenv("SQUACHSIM_INFO_TYPE") ? atoi(getenv("SQUACHSIM_INFO_TYPE")) : 6);
            const char* ven = getenv("SQUACHSIM_INFO_VENDOR");
            const char* nm  = getenv("SQUACHSIM_INFO_NAME");
            // The new card, fed as main.cpp feeds it, with a made-up history:
            // SQUACHSIM_INFO_CONF=0..2 for the pill, SQUACHSIM_INFO_FOLLOW for
            // FOLLOWING, SQUACHSIM_INFO_OLD=1 for the old panel.
            if (!getenv("SQUACHSIM_INFO_OLD")) {
                const DetectionInfo::CardLines L = DetectionInfo::cardLines(ty, ven, nm);
                InfoCard::Card c{};
                c.name = DetectionInfo::titleFor(ty, ven, nm);
                c.head = L.head; c.why = L.why; c.tip = L.tip; c.kindA = L.kindA; c.kindB = L.kindB;
                c.body = DetectionInfo::explainFor(ty, ven, nm, engine);
                c.type = ty;
                c.conf = getenv("SQUACHSIM_INFO_CONF") ? (uint8_t)atoi(getenv("SQUACHSIM_INFO_CONF")) : 2;
                c.history = true;
                c.following = getenv("SQUACHSIM_INFO_FOLLOW") != nullptr;
                snprintf(c.seen, sizeof c.seen, "%s", c.following ? "41X" : "12X");
                snprintf(c.places, sizeof c.places, "%s", c.following ? "3" : "1");
                snprintf(c.first, sizeof c.first, "%s", "07:40");
                InfoCard::feed(c, t);
            }
            Theme::drawInfoPanel(frame, frame.width(), frame.height(), t,
                                 DetectionInfo::titleFor(ty, ven, nm), DetectionInfo::explainFor(ty, ven, nm, engine));
        }
        else if (screen == "settings") uiSettingsTick(frame, t, engine);
        else if (screen == "detfilter") uiDetFilterTick(frame, t, engine);
        else if (screen == "power")    uiPowerTick(frame, t, engine);
        else if (screen == "security") uiSecurityTick(frame, t, engine);
        else if (screen == "ignorelist") uiIgnoreListTick(frame, t);
        else if (screen == "light")    uiLightTick(frame, t, engine);
#if SQW_SD_SAVE
        else if (screen == "saveask")  { frame.fillRect(0, 0, frame.width(), frame.height(), Theme::BG); Ask::draw(frame, SdSave::question(false)); }
#endif
        else if (screen == "desk")     {
            // SQUACHSIM_WAIT: a serious card up with this many behind it. SQUACHSIM_NOTE: the watch panel.
            if (const char* e = getenv("SQUACHSIM_WAIT")) {
                static Detection wd; static bool put = false;
                if (!put) { put = true; simMakeDetection(wd, DetectionType::AXON, t); uiDeskAlert(wd, t); }
                uiDeskSetWaiting((uint8_t)atoi(e), DetectionType::ALPR);
            }
            uiDeskTick(frame, t, engine);
            if (getenv("SQUACHSIM_NOTE")) {
                if (Notice::up(t) == Notice::Kind::NONE)
                    Notice::show(Notice::Kind::WATCH, DetectionType::AIRTAG, "MY KEYS ARE BACK", "Last seen 3 hours ago.", "HUNT IT", Theme::GREEN, 0);
                Notice::draw(frame, t, Theme::computeButtonBar(frame.width(), frame.height()).y - 4);
            }
        }
        else if (screen == "busy")     uiBusyTick(frame, t);
        else if (screen.rfind("guide", 0) == 0) uiGuideTick(frame, t, engine);
        else if (screen.rfind("room", 0) == 0 && screen != "roomsense") uiRoomTick(frame, 48000);
#if SQW_BATTERY
        else if (screen == "battery")  uiBatteryTick(frame, t + 42 * 600000u);
#endif
        else if (screen == "zonecard") { uiClearTick(frame, t, engine, true, false); uiZoneCardDraw(frame, t); }
        else if (screen == "spectrum") {
            // SQUACHSIM_SPECTRUM=quiet|wifi|camera|jammer: a made-up band.
            // SQUACHSIM_SPECMARK=MHz puts the marker on.
            s_ownLook = true;
            static bool started = false;
            const char* sc = getenv("SQUACHSIM_SPECTRUM"); if (!sc) sc = "wifi";
            static TFT_eSprite* glass = &frame;
            auto out = [](int y, int w, int n, uint16_t* px) { for (int j = 0; j < n; j++) for (int x = 0; x < w; x++) glass->drawPixel(x, y + j, px[j * w + x]); };
            const bool first = !started;
            if (!started) { SpectrumModel::reset(); SpectrumSigs::reset(); uiSpectrumInit(&frame, frame.width(), frame.height()); frame.setColorDepth(16); started = true; }
            static uint32_t rs = 7; auto rnd = [&](int n) { rs = rs * 1103515245u + 12345u; return (int)((rs >> 16) % (uint32_t)n); };
            static uint32_t n = 0; n++;
            static int bt[6];
            for (int& b : bt) b = rnd(SpectrumModel::BINS);
            const bool ovOn = rnd(100) < 55; const int ovAt = 2450 + rnd(16);
            const bool ap1 = rnd(100) < 22, ap6 = rnd(100) < 9, ap11 = rnd(100) < 55;
            for (int h = 0; h < SpectrumModel::HOPS; h++) {
                uint8_t lv[SpectrumModel::HOP_MAX], hit[SpectrumModel::HOP_MAX];
                for (int i = 0; i < SpectrumModel::hopBins(h); i++) {
                    const int b = SpectrumModel::HOP_AT[h] + i;
                    int v = rnd(5), pct = 0;
                    auto hump = [&](int mhz, int half, int top, int duty) {
                        const int d = abs(b - SpectrumModel::mhzBin(mhz)), e = half * 64 / 10;
                        if (d < e + 14) { const int x = d < e ? top : top - (d - e) * 6; if (x + rnd(7) > v) v = x + rnd(9) - 4; if (d < e && pct < duty) pct = duty; }
                    };
                    if (strcmp(sc, "quiet")) {
                        if (ap1) hump(2412, 8, 34, 40); if (ap6) hump(2437, 8, 26, 30); if (ap11) hump(2462, 8, 70, 60);
                        for (int k = 0; k < 6; k++) if (abs(b - bt[k]) < 4) { v = 40 + rnd(20); pct = 60; }
                    }
                    if (!strcmp(sc, "camera")) hump(2432, 4, 62, 100);
                    if (!strcmp(sc, "oven") && ovOn) hump(ovAt, 6, 58, 80);
                    if (!strcmp(sc, "jammer")) { v = 52 + rnd(26); pct = 100; }
                    lv[i] = (uint8_t)(v < 0 ? 0 : v); hit[i] = (uint8_t)(pct * 16 / 100);
                }
                SpectrumModel::feed(h, lv, hit, 16);
            }
            SpectrumModel::endSweep(n * 60);
            SpectrumSigs::endSweep(n * 60);
            uiSpectrumPushRow(n * 60);
            // SQUACHSIM_SPECKEYS: uiSpectrumKey()'s letters, pressed 40 frames before the end.
            // SQUACHSIM_SPECTAP=x,y: a tap 10 frames before it.
            const char* tapAt = getenv("SQUACHSIM_SPECTAP"); int tx = 0, ty = 0;
            if (first && getenv("SQUACHSIM_SPECMARK")) { uiSpectrumDraw(out, n * 60); const int mx = (int)((atof(getenv("SQUACHSIM_SPECMARK")) - 2402) / 80 * frame.width()); uiSpectrumTouch(true, mx, frame.height() / 4, 0); uiSpectrumTouch(false, 0, 0, 60); }
            if (n == 460) for (const char* k = getenv("SQUACHSIM_SPECKEYS"); k && *k; k++) uiSpectrumKey(*k);
            if (tapAt && sscanf(tapAt, "%d,%d", &tx, &ty) == 2 && (n == 490 || n == 491)) uiSpectrumTouch(n == 490, tx, ty, n * 60);
            uiSpectrumDraw(out, n * 60);
        }
        else if (screen == "hunt")     { if (poseIdx == 12) huntFilm(engine, t); engine.loop(); if (getenv("SQUACHSIM_OFFER")) { static Detection od; simMakeDetection(od, (DetectionType)atoi(getenv("SQUACHSIM_OFFER")), t); uiHuntSetOffer(&od); } uiHuntTick(frame, t, engine); }
        // SQUACHSIM_SCANNING=1: still listening (the SCAN.LOG feed); =wifi for a WiFi scan.
        else if (screen == "rawscan")  {
            const bool scanning = getenv("SQUACHSIM_SCANNING") != nullptr;
            uiRawScanSetFoot(Notice::stripH() + 2);
            uiRawScanTick(frame, t, engine, !(scanning && !strcmp(getenv("SQUACHSIM_SCANNING"), "wifi")), !scanning);
            const int nb = Theme::computeButtonBar(frame.width(), frame.height()).y - 4;
            if (scanning) Notice::paused(frame, nb, 5400, 8000);
            else          Notice::strip(frame, nb, "LISTENING AGAIN", "Sweep done. Alerts are back on.", Theme::GREEN);
        }
        else if (screen == "phone")    uiPhoneTick(frame, t, engine);
        else if (screen == "meshmenu") uiMeshMenuTick(frame, t, engine);
        else if (screen == "roster" || screen == "squad") uiSquadTick(frame, t, engine);
        else if (screen == "meshwarn") uiMeshWarnTick(frame, t, engine);
        else if (screen == "phrase")   uiMeshPhraseTick(frame, t, engine);
        else if (screen == "compose")  uiMeshComposeTick(frame, t, engine);
        else if (screen == "watchalert") uiWatchAlertTick(frame, t, engine, true);
        else if (screen == "colorcheck") uiColorCheckTick(frame, t);
        else if (screen == "icons") {
            // Every detection type's icon, large, on a black ground: an icon
            // sheet for mockups and docs. 6 across; --size sets the cell.
            frame.fillRect(0, 0, frame.width(), frame.height(), 0x0000);
            const int cols = 6, cw = frame.width() / cols, ch = frame.height() / 3;
            // A third, not a half: several icons draw wider than 2s.
            const int s = (cw < ch ? cw : ch) / 3;
            for (int i = 1; i < (int)DetectionType::COUNT; i++) {
                const int k = i - 1;
                Theme::drawTypeIcon(frame, (DetectionType)i, (k % cols) * cw + cw / 2, (k / cols) * ch + ch / 2, s);
            }
        }
        else if (screen == "diagnostics") {
            // main.cpp fills this from board-specific globals the sim
            // has no equivalent for, so these are plausible stand-ins.
            // The frame timings are the real 40MHz arithmetic: 153,600
            // bytes at 16bpp is ~30.7ms of SPI, which is what makes
            // this screen worth rendering here at all -- it's how the
            // layout gets checked before the numbers mean anything.
            DiagnosticsInfo info{};
            info.hasRaw = true;
            info.rawTouching = false;
            info.rawA = 1820; info.rawB = 2140;
            info.touchValid = false;
            info.mappedX = 0; info.mappedY = 0;
            info.usingSavedCal = false;
            info.calA0 = 200; info.calA1 = 3800;
            info.calB0 = 200; info.calB1 = 3800;
            info.pushUs = 30700;
            // A plausible last screen, so the LAST line is laid out at its longest.
            info.lastScreenName = "WATCH";
            info.lastScreenUs   = 123400;
            // The black box at its longest: a dozen crashes, the newest with
            // a date and a version.
            info.bbReady    = true;
            info.bbKept     = 1834;
            info.bbCrashes  = 12;
            info.bbHaveLast = true;
            info.bbLast.epoch = 1789560000u;
            strncpy(info.bbLast.version, "1.11.0", sizeof info.bbLast.version - 1);
            // SQUACHSIM_CRASH: the crash lines too, for the tallest layout.
            if (getenv("SQUACHSIM_CRASH")) {
                info.crash.valid = true;
                info.crash.uptimeMs = 2521000; info.crash.heapFree = 38112; info.crash.heapBlock = 24564;
                info.crash.haveDump = true;
                strncpy(info.crash.task, "nimble_host", sizeof info.crash.task - 1);
                info.crash.pc = 0x400D1234; info.crash.btN = 3;
                info.crash.bt[0] = 0x400D5678; info.crash.bt[1] = 0x400D9ABC; info.crash.bt[2] = 0x400E0123;
            }
            info.frameUs = 41200;
            info.freeHeap = 180000;
            info.largestBlock = 110000;
            info.resetReason = "POWERON_RESET";
            info.boardName = "cyd";
            info.usingCapTouch = false;
#if defined(CYD_GPS)
            if (gps) {
                const Gnss::Fix& f = Gnss::fix();
                const Gnss::Sky k = Gnss::sky();
                info.gpsShown = true;
                info.gpsGood = Gnss::good(); info.gpsBad = Gnss::bad();
                info.view = k.view; info.heard = k.heard; info.used = f.used;
                info.accM = f.accM; info.lat7 = f.lat7; info.lon7 = f.lon7;
                info.fixAgeMs = f.atMs ? t - f.atMs : UINT32_MAX;
                info.fresh = Gnss::fresh(t); info.faked = Gnss::faked();
                // A drive in progress, so the render shows the wardrive lines.
                info.wdOn = true; info.wdState = 4;   // LOGGING
                info.wdWritten = 42; info.wdSkipped = 310; info.wdDropped = 0;
                info.wdFile = "/wigle-20261006-1200.csv";
            }
#endif
            uiDiagnosticsTick(frame, t, engine, info);
        }
        else if (screen == "boot")     uiBootTick(frame, t);
        else if (screen == "update" || screen == "updateask") uiUpdateTick(frame, t);
        else if (screen.rfind("uwota", 0) == 0) {      // uwota0 to uwota6: each step of an update over WiFi
            UwOta::View v; v.step = (UwOta::Step)(atoi(screen.c_str() + 5) % 7); v.version = "v1.56.48-Uber"; v.percent = v.step == UwOta::Step::DOWNLOADING ? 43 : 100;
            v.why = "No saved WiFi here could be joined"; uiUwOta(frame, v, true);
        }
        else if (screen == "nudge")    uiNudgeTick(frame, t, engine);
        else if (screen == "squadupdate") uiSquadUpdateTick(frame, t, engine);
        else if (screen == "invite")   uiInviteTick(frame, t, engine);
        else if (screen == "wifipass") uiWifiPassTick(frame, t);
        else if (screen == "wifinets") uiWifiNetsTick(frame, t);
        else if (screen == "myalerts") uiMyAlertsTick(frame, t);
        else if (screen == "watchlist") uiWatchListTick(frame, t);
        else if (screen == "alertkbd") uiWifiPassTick(frame, t);
        else if (screen == "wifiadd")  uiWifiAddTick(frame, t, engine);
        else if (screen == "lora") {
            SimLora::step(t);
            if (loraType && t >= loraTypeAt) {
                const size_t want = (t - loraTypeAt) / (2 * STEP_MS) + 1, len = strlen(loraType);
                for (; loraTyped < want && loraTyped <= len; loraTyped++)
                    uiLoraHomeKey(loraTyped < len ? loraType[loraTyped] : '\n', t);
            }
            uiLoraHomeTick(frame, t);
        }
        else if (screen == "lorachat") {
            SimLora::step(t);
            if (loraType && t >= loraTypeAt) {
                const size_t want = (t - loraTypeAt) / (2 * STEP_MS) + 1, len = strlen(loraType);
                for (; loraTyped < want && loraTyped < len; loraTyped++)
                    uiLoraChatKey(loraType[loraTyped] == '|' ? '\n' : loraType[loraTyped], t);
            }
            uiLoraChatTick(frame, t);
        }
        else if (screen == "sensing") {
            // HUMAN SENSING at this panel's size; SQUACHSIM_SENSE picks the room.
            simSenseStep(t);
            uiSensingTick(frame, t);
        }
        else if (screen == "lorasettings") {
            SimLora::step(t);
            // Typed into whatever edit line a --tap opened, from the capture
            // on; a '|' in the text is Enter.
            if (loraType && t >= loraTypeAt) {
                const size_t want = (t - loraTypeAt) / (2 * STEP_MS) + 1, len = strlen(loraType);
                for (; loraTyped < want && loraTyped < len; loraTyped++)
                    uiLoraSettingsKey(loraType[loraTyped] == '|' ? '\n' : loraType[loraTyped], t);
            }
            uiLoraSettingsTick(frame, t, loraRest);
        }
        else return false;
        return true;
    };

    // Letters typed on the on-screen keyboard as real taps, press then release, in
    // the middle of the keys it laid out. '^' holds the next one down, so a frame
    // can show it going down; '`' is DEL, '|' SHIFT, '~' the page of marks.
    auto simType = [&](const std::string& seq, uint32_t t, bool pass) {
        bool hold = false;
        for (char c : seq) {
            if (c == '^') { hold = true; continue; }
            const char want = c == '`' ? Qwerty::BKSP : c == '|' ? Qwerty::SHIFT : c == '~' ? Qwerty::SYM : c;
            const Qwerty::Key* k = Qwerty::keyStore();
            for (uint8_t i = 0; i < Qwerty::KEY_N; i++, k++) {
                if (k->ch != want && !(want >= 'a' && want <= 'z' && k->ch == want - 32) && !(want >= 'A' && want <= 'Z' && k->ch == want + 32)) continue;
                const int x = k->x + k->w / 2, y = k->y + k->h / 2;
                if (pass) uiWifiPassTouch(x, y, t, WifiPassTouch::DOWN); else uiPhoneTouch(x, y, t, PhoneTouch::DOWN);
                if (!hold) { if (pass) uiWifiPassTouch(x, y, t + 60, WifiPassTouch::UP); else uiPhoneTouch(x, y, t + 60, PhoneTouch::UP); }
                break;
            }
            tick(t + 80);
            hold = false;
            t += 120;
        }
    };

    // Per-screen init, where the screen has one.
    if      (screen == "clear" || screen == "zonecard") {
        // SQUACHSIM_FOLLOWED=1: the seeded AirTag has been with you across three places.
        if (getenv("SQUACHSIM_FOLLOWED")) for (uint8_t i = 0; i < engine.logCount(); i++) {
            Detection& r = *const_cast<Detection*>(engine.logAt(i));
            if (r.type != DetectionType::AIRTAG || !r.active) continue;
            const uint32_t t0 = 60000u, mn = 60000u;
            Places::reset(); Places::forceNewAt(t0, 407128000, -740060000, true); Trail::noteSighting(r, -78, t0); Trail::noteSighting(r, -74, t0 + 4 * mn);
            Places::forceNewAt(t0 + 17 * mn, 407210000, -739960000, false); Trail::noteSighting(r, -72, t0 + 17 * mn); Trail::noteSighting(r, -70, t0 + 22 * mn);
            Places::forceNewAt(t0 + 34 * mn, 407260000, -739900000, false); for (int n = 0; n < 12; n++) Trail::noteSighting(r, -58, t0 + 41 * mn - (11 - n) * 4100u);
            break;
        }
        uiClearInit(frame);
        // SQUACHSIM_ZONE=<index into Clock's table> shows the zone card on
        // that zone, for rendering one of them.
        if (const char* z = getenv("SQUACHSIM_ZONE")) Settings::setTimeZone((uint8_t)atoi(z));
    }
    else if (screen == "log") {
        // The second row ignored, so the screen shows its IGNORED tag. The
        // sim's NVS is in memory unless SQUACHSIM_NVS says otherwise, so
        // this does not follow any other render around.
        IgnoreList::begin();
        if (const Detection* d = engine.logAt(1)) IgnoreList::add(d->mac, d->type);
        // Three sightings in the black box, so the list shows the rows held
        // in RAM and then carries on into the ones kept in flash.
        BlackBox::begin();
        for (uint8_t i = 0; i < 3 && !noSeed; i++) {   // --noseed: an empty log
            Detection old{};
            for (int b2 = 0; b2 < 6; b2++) old.mac[b2] = (uint8_t)(0xA0 + i * 8 + b2);
            old.type = (DetectionType)(1 + i * 5);
            old.rssi = (int8_t)(-70 - i * 4);
            old.hits = (uint16_t)(2 + i);
            snprintf(old.name, sizeof old.name, "%s", i == 1 ? "Old Flipper" : "");
            BlackBox::noteDetection(old, false);
        }
        uiLogInit(frame);
    }
    else if (screen == "settings")   {
        uiSettingsInit(frame);
        // SQUACHSIM_PAGE=N opens a sub-page: 1 appearance, 2 system, 3 desk.
        if (const char* pg = getenv("SQUACHSIM_PAGE")) uiSettingsOpenPage((SettingsPage)atoi(pg));
        // SQUACHSIM_ROW=N: the row last tapped; _PEEK=N: the row held; _ASK=N: the row asking.
        // SQUACHSIM_OFFTYPES=n,n: kinds switched off first.
#if SQW_GRID
        // The pages of buttons. SQUACHSIM_BIGBTN=1: BIGGER BUTTONS on. SQUACHSIM_MODES=1:
        // MODE's menu. SQUACHSIM_TAPS="x,y;x,y": pressed there first, one after
        // the other. SQUACHSIM_HOLD="x,y": a finger resting there.
        if (getenv("SQUACHSIM_BIGBTN") && !Settings::bigButtons()) Settings::toggleBigButtons();
        if (getenv("SQUACHSIM_MODES")) uiSettingsGridModes(Settings::seriousLog() ? GridMode::LOG : GridMode::HOME);
        for (const char* p = getenv("SQUACHSIM_TAPS"); p && *p; p = strchr(p, ';') ? strchr(p, ';') + 1 : nullptr) {
            int tx = 0, ty = 0; bool out = false;
            if (sscanf(p, "%d,%d", &tx, &ty) != 2) break;
            uiSettingsTick(frame, 1000, engine);
            const SettingsRow r = uiSettingsGridTap(frame, tx, ty, out);
            switch (r) {
                case SettingsRow::DESK_MODE:       uiSettingsOpenPage(SettingsPage::DESK); break;
                case SettingsRow::WARDRIVE_PAGE:   uiSettingsOpenPage(SettingsPage::WARDRIVE); break;
                case SettingsRow::WATCH_SETTINGS:  uiSettingsOpenPage(SettingsPage::WATCH); break;
                case SettingsRow::FONTS:           uiSettingsOpenPage(SettingsPage::FONTS); break;
#if SQW_SOUND_ROWS
                case SettingsRow::SOUND:           uiSettingsOpenPage(SettingsPage::SOUND); break;
                case SettingsRow::SOUND_EACH:      uiSettingsOpenPage(SettingsPage::SOUND_EACH); break;
#endif
                case SettingsRow::PRIVACY:         Settings::togglePrivacyMode(); break;
                case SettingsRow::BIG_BUTTONS:     Settings::toggleBigButtons(); break;
                case SettingsRow::RESET_STATS: case SettingsRow::RESTORE_DEFAULTS: uiSettingsSetConfirm(r); break;
#if SQW_SD_SAVE
                case SettingsRow::SD_SAVE:         Settings::toggleSdSave(); break;
                case SettingsRow::SD_LOAD:         SdSave::look(); uiSettingsSetConfirm(r); break;
#endif
                default: break;
            }
            if (out) fprintf(stderr, "settings: BACK, out\n");
            else if (r != SettingsRow::NONE) fprintf(stderr, "settings: row %d\n", (int)r);
        }
        if (const char* v = getenv("SQUACHSIM_HOLD")) {
            int tx = 0, ty = 0, ax, ay;
            if (sscanf(v, "%d,%d", &tx, &ty) == 2) { uiCardsPress(false, false, 0, 0, 1000, ax, ay); uiCardsPress(true, true, tx, ty, 1001, ax, ay); }
        }
#endif
        if (const char* v = getenv("SQUACHSIM_ROW"))  uiSettingsNoteChanged((SettingsRow)atoi(v), 1);
        if (const char* v = getenv("SQUACHSIM_PEEK")) uiSettingsPeek((SettingsRow)atoi(v), 200);
        if (const char* v = getenv("SQUACHSIM_ASK"))  uiSettingsSetConfirm((SettingsRow)atoi(v));
        if (const char* v = getenv("SQUACHSIM_OFFTYPES")) for (const char* p = v; p && *p; p = strchr(p, ',') ? strchr(p, ',') + 1 : nullptr) Settings::toggleType((DetectionType)atoi(p));
    }
    else if (screen == "security" && getenv("SQUACHSIM_ASK")) { uiSecurityInit(frame); uiSecurityAsk((SecurityRow)atoi(getenv("SQUACHSIM_ASK"))); }
    else if (screen == "detfilter")  { uiDetFilterInit(frame); if (getenv("SQUACHSIM_ASK")) uiDetFilterTap((DetectionType)atoi(getenv("SQUACHSIM_ASK"))); }
#if SQW_SD_SAVE
    else if (screen == "saveask")    { SdSave::look(); }
#endif
    else if (screen == "desk")       {
        uiDeskInit(frame);
        if (getenv("SQUACH_TIMER")) uiDeskTapTimer(now);
        // SQUACHSIM_EPOCH=<unix seconds> sets the clock, for rendering a
        // particular time (a two-digit hour, a PM).
        if (const char* ep = getenv("SQUACHSIM_EPOCH")) Clock::setEpoch((uint32_t)strtoul(ep, nullptr, 10));
        if (getenv("SQUACH_ALERT") && engine.logAt(0)) uiDeskAlert(*engine.logAt(0), now);
    }
    else if (screen == "rawscan")    { engine.startRawBleScan(); uiRawScanInit(frame, true); }
    else if (screen == "watchalert") {
        // Watching the seeded AirTag, with a signal that has been climbing for
        // the last twenty seconds -- so the screen has a name, a type and a
        // trend to show.
        const uint8_t tile[6] = { 0x10, 0x11, 0x12, 0x13, 0x14, 0x15 };
        engine.watchBle(tile, "AirTag", DetectionType::AIRTAG);
        engine.watchLookAt(0);
        static const int8_t R[] = { -89, -86, -87, -83, -80, -81, -76, -73, -70, -67, -64, -61 };
        for (int8_t r : R) engine.checkWatchBle(tile, r);
        uiWatchAlertInit(frame);
    }
    else if (screen == "diagnostics") uiDiagnosticsInit(frame);
    else if (screen == "colorcheck") { Serious::plain(true); uiColorCheckInit(frame); }   // as main.cpp does
    else if (screen == "icons")      {}
    else if (screen == "boot")       uiBootInit(frame);
    else if (screen == "updateask")  { uiUpdateInit(frame); uiUpdateAskWifi(true); }
    else if (screen == "update")     { if (getenv("SQUACHSIM_UPDATEOUT")) OtaCore::noteAvailable("v99.56.48-Uber", ""); uiUpdateInit(frame); if (const char* q = getenv("SQUACHSIM_UPDATEQR")) uiUpdateShowQr(true, atoi(q) == 2); }   // SOURCE open, or 2: UPDATER
    else if (screen == "nudge")      { const uint8_t v[3] = { 1, 7, 6 }; uiNudgeInit(frame, "NIGHTOWLS", v, 30, 0); }
    else if (screen == "squadupdate") uiSquadUpdateInit(frame);
    else if (screen == "invite") {
        // --pose N picks the page: 0 offering, 1 asked, 2 code, 3 sending, 4 joined,
        // 5 failed, 6 waiting, 7 done. Even poses after 5 are the inviter's side.
        uiInviteInit(frame);
        static const MeshTalk::InviteState PAGES[] = { MeshTalk::InviteState::OFFERING, MeshTalk::InviteState::ASKED,
            MeshTalk::InviteState::CODE, MeshTalk::InviteState::SENDING, MeshTalk::InviteState::JOINED, MeshTalk::InviteState::FAILED,
            MeshTalk::InviteState::WAITING, MeshTalk::InviteState::DONE };
        const int p = (poseIdx >= 0 && poseIdx < 8) ? poseIdx : 2;
        uiInviteDemo(PAGES[p], 4821, p == 1 || p == 4 || p == 6 ? "BIGFOOT" : "YETI", p == 0 || p == 3 || p == 5 || p == 7);
    }
    else if (screen == "wifipass")   { uiWifiPassInit(frame, "HomeNet"); simType(typeSeq, now, true); }
#if SQW_BATTERY
    else if (screen == "battery") {
        // SQUACHSIM_BATT: the percent now, after seven hours off the cable. 0 = on it.
        static int pct; static bool chg;
        const int want = getenv("SQUACHSIM_BATT") ? atoi(getenv("SQUACHSIM_BATT")) : 72;
        chg = want == 0;
        uiClearSetBatterySource([](uint8_t& p, bool& c) { p = (uint8_t)pct; c = chg; return true; });
        for (int i = 42; i >= 0; i--) { pct = chg ? 64 : want + i * (100 - want) / 42; uiBatteryNote(now + (42 - i) * 600000u); }
        Settings::noteRunMinutes(1, 350); Settings::noteRunMinutes(2, 430);
        uiBatterySetUse(BattLog::use(200, Theme::large(), 240, false, true));
    }
#endif
    else if (screen == "busy") {
        // The seeded log, as if it all came during a hunt.
        for (uint8_t i = 0; i < engine.logCount(); i++) {
            Detection* d = const_cast<Detection*>(engine.logAt(i));
            d->restored = false; d->firstSeen = now > 40000u * (i + 1) ? now - 40000u * (i + 1) : now;
        }
        uiBusyCollect(engine, 0, now);
    }
    // guide: the list. guide3: its page 3.
    else if (screen.rfind("guide", 0) == 0) { uiGuideInit(); if (screen != "guide") uiGuideOpen(atoi(screen.c_str() + 5)); }
    else if (screen.rfind("room", 0) == 0) {
        // room: the words first. roomrun: 47 s in. roomdone: the list. roomnone: a clean room. roomdeaf: no Bluetooth.
        RoomCheck::open(); uiRoomInit();
        if (screen != "room") RoomCheck::start(1000, 0, 0);
        static const struct { DetectionType ty; int db; const char* mk; const char* nm; uint8_t own; uint8_t ch; Confidence c; } R[] = {
            { DetectionType::CAMERA, -48, "Wyze", "", 0, 6, Confidence::HIGH_CONF }, { DetectionType::LISTENER, -57, "Sonos", "Bedroom", 0, 11, Confidence::HIGH_CONF },
            { DetectionType::AIRTAG, -63, "Apple", "", OWNER_AWAY, 0, Confidence::MED_CONF }, { DetectionType::CAMERA, -71, "Tuya", "", 0, 1, Confidence::LOW_CONF },
            { DetectionType::RING, -84, "Ring", "", 0, 6, Confidence::HIGH_CONF }, { DetectionType::TILE, -88, "Tile", "", OWNER_WITH, 0, Confidence::HIGH_CONF },
            { DetectionType::GOOGLE_TAG, -91, "Chipolo", "", OWNER_AWAY, 0, Confidence::MED_CONF } };
        if (screen == "roomrun" || screen == "roomdone") for (uint8_t i = 0; i < 7; i++) {
            Detection d{}; d.type = R[i].ty; d.rssi = (int8_t)R[i].db; d.vendor = R[i].mk; d.owner = R[i].own; d.channel = R[i].ch; d.conf = R[i].c;
            d.mac[5] = i + 1; d.firstSeen = d.lastSeen = 2000 + i; snprintf(d.name, sizeof d.name, "%s", R[i].nm); RoomCheck::look(d);
        }
        RoomCheck::tick(2500, 9, screen == "roomdeaf" ? 0 : 9);
        if (screen != "room" && screen != "roomrun") RoomCheck::finish();
    }
    else if (screen == "watchlist") {
        // SQUACHSIM_WATCH: how many are on it (default 3). tab 1: the picked one's alerts.
        const int want = getenv("SQUACHSIM_WATCH") ? atoi(getenv("SQUACHSIM_WATCH")) : 3;
        static const struct { DetectionType ty; const char* nm; bool ble; } W[8] = {
            { DetectionType::AIRTAG, "MY KEYS", true }, { DetectionType::SAMSUNG_TAG, "THE DOG", true },
            { DetectionType::CAMERA, "NEIGHBOR'S CAM", false }, { DetectionType::TILE, "BACKPACK", true },
            { DetectionType::RING, "FRONT DOOR", false }, { DetectionType::DRONE, "THAT DRONE", true },
            { DetectionType::META, "GLASSES GUY", true }, { DetectionType::UNKNOWN, "ODD SPEAKER", true } };
        WatchList::clear();
        for (int i = 0; i < want && i < 8; i++) {
            const uint8_t m[6] = { 0x02, 0xAA, 0, 0, 0, (uint8_t)(i + 1) };
            WatchList::add(m, W[i].ble, W[i].nm, W[i].ty, now);
            if (i < 3) WatchList::heard(m, W[i].ble, (int8_t)(-50 - i * 9), now);
        }
        WatchList::tick(now);
        uiWatchListInit(frame);
        if (tabIdx == 1) uiWatchListTap(0);
        // SQUACHSIM_TAPS="x,y;x,y": real taps, through its own hit test.
        for (const char* p = getenv("SQUACHSIM_TAPS"); p && *p; p = strchr(p, ';') ? strchr(p, ';') + 1 : nullptr) {
            int x = 0, y = 0, row = 0;
            if (sscanf(p, "%d,%d", &x, &y) != 2) break;
            const WatchListHit h = uiWatchListHit(frame, x, y, &row);
            if (h == WatchListHit::ROW) uiWatchListTap(row);
            if (h == WatchListHit::PAGE) uiWatchListPage();
            printf("watchlist tap %d,%d: hit %d row %d\n", x, y, (int)h, row);
        }
    }
    else if (screen == "wifinets")   uiWifiNetsInit(frame);
    else if (screen == "myalerts" || screen == "alertkbd") {
        // A list like the one the feature was asked for: patrol cars by
        // their routers' names, the county's too, and one with no label.
        MyAlerts::begin();
        MyAlerts::clear();
        if (!getenv("SQUACHSIM_MYALERTS_EMPTY")) {
            MyAlerts::add("veh9*", "CITY PD");
            MyAlerts::add("cty??", "COUNTY");
            MyAlerts::add("*-pd-*", "");
        }
        if (screen == "myalerts") uiMyAlertsInit(frame);
        else if (getenv("SQUACHSIM_ADDR")) uiWifiPassInitText(frame, "ADDRESS, COLONS OPTIONAL", "LIKE A4C138112233", "", 17, false);   // ADD on the WATCH LIST
        else if (getenv("SQUACHSIM_LABEL")) uiWifiPassInitText(frame, "NAME FOR", "A4:C1:38:11:22:33", getenv("SQUACHSIM_LABEL"), 16, true, false, true);
        else uiWifiPassInitText(frame, "WIFI NAME TO WATCH", "* = anything, ? = one", "veh9*", MyAlerts::PAT_MAX, false);
        simType(typeSeq, now, true);
    }
    else if (screen == "lora") {
        SimLora::Config lc;
        lc.captureAt = now + (uint32_t)frames * STEP_MS;
        lc.quietSecs = getenv("SQUACHSIM_LORAQUIET") ? (uint16_t)atoi(getenv("SQUACHSIM_LORAQUIET")) : 0;
        lc.net       = tabIdx ? 1 : 0;
        lc.unread    = getenv("SQUACHSIM_LORANEW") ? (uint16_t)atoi(getenv("SQUACHSIM_LORANEW")) : 0;
        // LORA TX set, not cycled blind: the NVS shim may remember a run.
        const bool tx = getenv("SQUACHSIM_LORATX") || getenv("SQUACHSIM_LORATYPE");
        for (int g = 0; g < 3 && (Settings::loraTxDbm() != 0) != tx; g++) Settings::cycleLoraTx();
        SimLora::begin(lc);
        simLoraPick(lc.net);
        uiLoraHomeInit(frame);
        uiLoraHomeSetNet(lc.net);
        if (tabIdx == 2) uiLoraHomeShowDms();     // --tab 2: the DMs tab
    }
    else if (screen == "lorachat") {
        SimLora::Config lc;
        lc.captureAt = now + (uint32_t)frames * STEP_MS;
        lc.net       = tabIdx ? 1 : 0;
        const bool tx = getenv("SQUACHSIM_LORATX") || getenv("SQUACHSIM_LORATYPE");
        for (int g = 0; g < 3 && (Settings::loraTxDbm() != 0) != tx; g++) Settings::cycleLoraTx();
        SimLora::begin(lc);
        simLoraPick(lc.net);
        uiLoraChatSelect(tabIdx == 2 ? 2 : lc.net);
        // --tab 2: the DMs list; SQUACHSIM_DMPEER=3b1c9a00 opens that conversation.
        // SQUACHSIM_DMNET=1: that conversation is on MeshCore (4e0a7f12 is JERSEY DVL).
        if (const char* dp = getenv("SQUACHSIM_DMPEER"))
            uiLoraChatOpenDm((uint32_t)strtoul(dp, nullptr, 16), getenv("SQUACHSIM_DMNET") ? Lora::Proto::MESHCORE : Lora::Proto::MESHTASTIC);
        uiLoraChatInit(frame);
    }
    else if (screen == "sensing") {
        simSenseBegin(now);
        uiSensingInit(frame);
    }
    else if (screen == "lorasettings") {
        SimLora::Config lc;
        lc.captureAt = now + (uint32_t)frames * STEP_MS;
        SimLora::begin(lc);
        simLoraPick(tabIdx ? 1 : 0);
        uiLoraSettingsInit(frame, true);
    }
    else if (screen == "wifiadd")    uiWifiAddInit(frame);
    else if (screen == "meshmenu")   uiMeshMenuInit(frame);
    else if (screen == "roster" || screen == "squad") {
        // Three members, through the real paths: an advert each so Mesh knows
        // their look, then a sealed HELLO each so MeshTalk puts them on the
        // roster. --pose 1 marks the first of them as still in range.
        // `squad` is the same seeding on the in-range page (SQUAD from the
        // main screen), which wants --pose 1 to have anybody in range.
        if (!Settings::meshDetect()) Settings::cycleMeshDetect();
        if (!Settings::messagesOn()) Settings::toggleMessages();
        MeshTalk::setPhrase("GIBSON MOTHMAN PHREAK NESSIE ZEROCOOL");
        struct Seed { uint8_t mac[6]; uint8_t nick, outfit, shade; const char* name; uint8_t met; };
        static const Seed SEEDS[] = {
            { { 0x24, 0x0A, 0xC4, 0x01, 0x00, 0x01 }, 4, 12, 2, "BIGFOOT", 7 },
            { { 0x24, 0x0A, 0xC4, 0x02, 0x00, 0x02 }, 6,  3, 1, nullptr,   2 },
            { { 0x24, 0x0A, 0xC4, 0x03, 0x00, 0x03 }, 9,  5, 0, "YETI",    1 },
        };
        // Seeded in the past, so that by render time only the one advertised
        // again below is still in range.
        const uint32_t renderNow = SimClock::nowMs;
        SimClock::nowMs = renderNow - 3u * 3600000u;
        uint32_t ctr = 100;
        for (const Seed& sd : SEEDS) {
            SquachMesh::Peer p{};
            p.nick = sd.nick; p.outfit = sd.outfit; p.shade = sd.shade;
            if (sd.name) { p.custom = true; snprintf(p.name, sizeof p.name, "%s", sd.name); }
            uint8_t ad[SquachMesh::LEN_MAX + 2] = { (uint8_t)(SquachMesh::COMPANY_ID & 0xFF), (uint8_t)(SquachMesh::COMPANY_ID >> 8) };
            const size_t an = SquachMesh::encode(p, ad + 2);
            Mesh::onManufacturerData(ad, an + 2, sd.mac, millis());
            // met N times: N hellos, each after the six-minute freshness ran out.
            for (uint8_t k = 0; k < sd.met; k++) {
                uint8_t f[MeshMsg::FRAME_MAX];
                const uint8_t hv[3] = { 1, 7, 9 };
                const size_t n = MeshMsg::sealHello(MeshCrypto::impl(), sd.mac, ctr++, hv, f, sizeof f);
                MeshTalk::onFrame(sd.mac, f, n, sd.name ? sd.name : "");
                SimClock::nowMs += 7 * 60000;
                MeshTalk::tick(millis());
            }
        }
        SimClock::nowMs = renderNow;
        MeshTalk::tick(millis());
        // Only the first is still around: the others were heard long ago.
        if (poseIdx == 1) {
            SquachMesh::Peer p{}; p.nick = 4; p.outfit = 12; p.shade = 2; p.custom = true;
            snprintf(p.name, sizeof p.name, "%s", "BIGFOOT");
            uint8_t ad[SquachMesh::LEN_MAX + 2] = { (uint8_t)(SquachMesh::COMPANY_ID & 0xFF), (uint8_t)(SquachMesh::COMPANY_ID >> 8) };
            const size_t an = SquachMesh::encode(p, ad + 2);
            Mesh::onManufacturerData(ad, an + 2, SEEDS[0].mac, millis());
        }
        uiSquadInit(frame, screen == "roster");
    }
    else if (screen == "phrase")     {
        uiMeshPhraseInit(frame);
        if (phraseMode >= 0) uiMeshPhraseDemo((uint8_t)phraseMode);
    }
    else if (screen == "compose")    uiMeshComposeInit(frame);
    else if (screen == "phone")      {
        // Set rather than toggled: the NVS shim may remember a previous run.
        if (Settings::phoneQwerty() != qwerty) Settings::togglePhoneQwerty();
        if (getenv("SQUACHSIM_MESSAGE")) uiPhoneInitMessage(frame, getenv("SQUACHSIM_MESSAGE"));
        else uiPhoneInit(frame);
        uint32_t tnow = now;
        if (!qwerty) {
            // Key centres, computed the same way ui_phone.cpp lays them out.
            for (size_t i = 0; i < typeSeq.size(); i++) {
                if (typeSeq[i] == '.') { tnow += 900; continue; }
                const int k = typeSeq[i] - '0';
                if (k < 0 || k > 11) continue;
                const int kx = 78 + (164 - (48 * 3 + 3 * 2)) / 2 + (k % 3) * 51 + 24;
                const int ky = 8 + 60 + (k / 3) * 33 + 15;
                uiPhoneTouch(kx, ky, tnow, PhoneTouch::DOWN);
                tnow += 120;
            }
        } else {
            tick(tnow);                  // the screen lays its keys out on draw
            simType(typeSeq, tnow, false);
        }
#if SQW_LETTER_WHEEL
        // SQUACHSIM_TYPE=BIG turns the wheel to each letter; _TURN=n steps it on.
        if (const char* ty = getenv("SQUACHSIM_TYPE")) for (; *ty; ty++) { for (int k = 0; k < *ty - 'A'; k++) uiPhoneWheel(1); uiPhoneWheelTake(); }
        if (const char* tn = getenv("SQUACHSIM_TURN")) for (int k = atoi(tn); k; k += k > 0 ? -1 : 1) uiPhoneWheel(k > 0 ? 1 : -1);
#endif
    }
    else if (screen == "hunt")       {
        // A minute of walking about is played before the picture, so the chart
        // has something in it. --pose 1: in your hand, CAUGHT! 3: closing in.
        // 4: walking away. 5: gone quiet. 6: lost. 7: a WiFi target, steady.
        // 8: half way round a turn. 9: the turn's arrow. 10: a turn with no
        // answer. 11: caught, and with --frames 90 the ending.
        g_simHuntFeed = false;
        uint8_t hm[6] = { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66 };
        if (poseIdx == 11)                              // one of the log's own, so RING IT can be there
            for (uint16_t i = 0; i < engine.logCount(); i++)
                if (engine.logAt(i) && engine.logAt(i)->type == DetectionType::AIRTAG) memcpy(hm, engine.logAt(i)->mac, 6);
        if (poseIdx == 2) {
            // --pose 2: a hunted iPhone took a new ID, and the screen asks.
            static const uint8_t ADV[] = { 0x02, 0x01, 0x1A, 0x0A, 0xFF, 0x4C, 0x00, 0x10, 0x05, 0x03, 0x1C, 0x12, 0x34, 0x56 };
            const uint8_t nm[6] = { 0x6E, 0x22, 0x33, 0x44, 0x55, 0x77 };
            engine.huntBle(hm, "(iPhone?)", rawBleKindOf(ADV, sizeof ADV));
            engine.checkHuntBle(hm, -64); SimClock::nowMs += 2100;
            engine.checkHuntBle(hm, -62); SimClock::nowMs += 12000;
            engine.checkHuntSwap(nm, -63, ADV, sizeof ADV, millis());
        } else
        engine.huntBle(hm, poseIdx == 1 ? "BIGFOOT" : poseIdx == 7 ? "Living Room Camera 2.4" : "AirTag");
        if (poseIdx == 12) { uiHuntInit(frame); g_simHuntAt = 0; }   // huntFilm() plays the walk
        else if (poseIdx == 1 || poseIdx >= 3) {
            const float end = poseIdx == 1 || poseIdx == 11 ? -35.0f : poseIdx == 3 ? -52.0f : poseIdx == 4 ? -74.0f : -61.0f;
            uiHuntInit(frame);                          // the minute happens on this screen
            for (int i = 0; i < 180; i++) {
                const float u = i / 179.0f, wob = 3.0f * sinf(i * 1.7f) * sinf(i * 0.31f);
                float v = u < 0.7f ? -92.0f + 40.0f * sinf(u * 4.0f) : 0;
                if (u >= 0.7f) { const float a = -92.0f + 40.0f * sinf(2.8f), k = (u - 0.7f) / 0.3f; v = a + (end - a) * k; }
                if (i > 60 && i < 85) { SimClock::nowMs += 300; engine.loop(); continue; }   // round a corner
                engine.checkHuntBle(hm, (int8_t)(v + wob));
                SimClock::nowMs += 300;
                engine.loop();
            }
            if (poseIdx == 5 || poseIdx == 6)
                for (int i = 0; i < (poseIdx == 5 ? 30 : 140); i++) { SimClock::nowMs += 300; engine.loop(); }
            else {
                g_simHuntAt = end;
                g_simHuntRate = poseIdx == 3 ? 1.5f : poseIdx == 4 ? -1.5f : 0.0f;
            }
            if (poseIdx >= 8 && poseIdx <= 10) {
                engine.huntTurn(millis());
                const uint32_t t0 = SimClock::nowMs, len = engine.huntMeter().sweep().leftMs(t0);
                const uint32_t until = t0 + (poseIdx == 8 ? len * 6 / 10 : len + 200);
                for (int i = 0; SimClock::nowMs < until; i++) {
                    const float th = (SimClock::nowMs - t0) * 6.2831853f / len - 4.1f;        // it is at 235 degrees
                    const float v = poseIdx == 10 ? -61.0f + 5.0f * sinf(i * 1.9f) : -58.0f - 6.0f * (1 - cosf(th)) + 1.5f * sinf(i * 1.7f);
                    engine.checkHuntBle(hm, (int8_t)v);
                    SimClock::nowMs += 300;
                    engine.loop();
                }
                g_simHuntRate = 0;
            }
            now = SimClock::nowMs;                      // and the pictures carry on from there
        }
    }
    else if (screen == "alert")      {
        const Detection* d = nullptr;
        if (alertType >= 0) {
            for (uint16_t i = 0; i < engine.logCount(); i++) {
                const Detection* c = engine.logAt(i);
                if (c && (int)c->type == alertType) { d = c; break; }
            }
            // A kind the seed list does not carry (AXON, RAVEN, the trackers)
            // is made up on the spot from its emulator profile, the way the
            // live emulator's T command does -- so every kind can be alerted on.
            static Detection synth;
            if (!d && simMakeDetection(synth, (DetectionType)alertType, SimClock::nowMs)) d = &synth;
            if (!d) {
                fprintf(stderr, "no seeded detection or emulator profile of type %d\n",
                        alertType);
                return 1;
            }
        } else {
            d = engine.logAt(0);
        }
        if (!d) { fprintf(stderr, "no seeded detection to alert on\n"); return 1; }
        // The trail, the way a tag that has been with you for 41 minutes
        // would carry it: three stops (home, a place, here) 1.3 and 0.8 km
        // apart, away from its owner for two hours, a minute of signal
        // closing in. Written onto the engine's own row, which is what the
        // card re-reads each frame. SQUACHSIM_TRAIL=0 leaves the row bare.
        {
            const char* tr = getenv("SQUACHSIM_TRAIL");
            if (!tr || atoi(tr) != 0) {
                Detection& row = *const_cast<Detection*>(d);
                const uint32_t t0 = 60000u;                       // minute 1 of uptime
                Places::reset();
                Places::forceNewAt(t0, 407128000, -740060000, true);
                Trail::noteSighting(row, -78, t0);
                Trail::noteSighting(row, -74, t0 + 4u * 60000u);
                Places::forceNewAt(t0 + 17u * 60000u, 407210000, -739960000, false);
                Trail::noteSighting(row, -72, t0 + 17u * 60000u);
                Trail::noteSighting(row, -70, t0 + 22u * 60000u);
                Places::forceNewAt(t0 + 34u * 60000u, 407260000, -739900000, false);
                const uint32_t tEnd = t0 + 41u * 60000u;
                for (int i = 0; i < 12; i++) Trail::noteSighting(row, (int8_t)(-78 + i * 2), tEnd - (11 - i) * 4100u);
                row.rssi = -58;
                switch (row.type) {
                    case DetectionType::AIRTAG: case DetectionType::SAMSUNG_TAG:
                    case DetectionType::GOOGLE_TAG: case DetectionType::TILE:
                        row.owner = OWNER_AWAY;
                        row.ownerMin = (uint16_t)(tEnd / 60000u - 120u);   // apart from its owner for two hours
                        break;
                    default: break;
                }
                // SQUACHSIM_OWNER=1/2/3: the tag's owner state (1 with, 2 away, 3 never set up).
                if (const char* ow = getenv("SQUACHSIM_OWNER")) row.owner = (uint8_t)atoi(ow);
                if (row.type == DetectionType::AIRTAG && row.owner == OWNER_NONE) snprintf(row.name, sizeof row.name, "Not set up");
                row.hits = 7;
                row.firstSeen = t0;
                row.lastSeen  = tEnd;
                row.active = true;
                SimClock::nowMs = tEnd;
                now = SimClock::nowMs;
                // An afternoon, so the stops read as times of day.
                if (!getenv("SQUACHSIM_EPOCH")) Clock::setEpoch(1795185780u);
            }
        }
        // SQUACHSIM_SPARK=-84:-80:...: its last minute of signal, oldest first.
        if (const char* sp = getenv("SQUACHSIM_SPARK")) {
            Detection& row = *const_cast<Detection*>(d);
            row.sparkCount = row.sparkHead = 0;
            for (const char* q = sp; q && *q; q = strchr(q, ':') ? strchr(q, ':') + 1 : nullptr) {
                row.rssi = (int8_t)atoi(q); row.spark[row.sparkHead] = row.rssi;
                row.sparkHead = (uint8_t)((row.sparkHead + 1) % Detection::SPARK_N);
                if (row.sparkCount < Detection::SPARK_N) row.sparkCount++;
            }
        }
        uiAlertInit(frame, *d);
#if defined(CYD_GPS)
        if (gps) {
            gpsFeed(now);
            uiAlertSetPlace(true, Gnss::fix().lat7, Gnss::fix().lon7, false);
        }
#endif
        // The banners, the way main.cpp sets them: after init, which clears them.
        if (alertFirst)    uiAlertSetFirst(true);
        if (alertNight)    uiAlertSetNight(true);
        if (alertLastFree) uiAlertSetLastFree(true);
    }

    // After uiSettingsInit(), which clears any pending question.
    if (confirmRow >= 0) uiSettingsSetConfirm((SettingsRow)confirmRow);
    // --scroll drives whichever list is on screen, not just SETTINGS. Every
    // one of them clamps at the bottom now, and a flag that could only reach
    // one of the eight could only ever test one of them.
    for (int k = 0; k < scrollBy; k++) {
        if      (screen == "log")        uiLogScroll(1);
        else if (screen == "rawscan")    uiRawScanScroll(1);
        else if (screen == "power")      uiPowerScroll(1);
        else if (screen == "security")   uiSecurityScroll(1);
        else if (screen == "light")      uiLightScroll(1);
        else if (screen == "detfilter")  uiDetFilterScroll(1);
        else if (screen == "ignorelist") uiIgnoreListScroll(1);
        else if (screen == "lorasettings") uiLoraSettingsScrollBy(26);
        else                             uiSettingsScroll(1);
    }

    auto tapAt = [&](int x, int y, uint32_t when) {
        if (screen == "lorasettings") { uiLoraSettingsTap(x, y, when); return; }
        if (screen == "clear" || screen == "log") uiTerminalTouch(x, y, true, true, when), uiTerminalTouch(x, y, false, false, when);
    };
    for (int i = 0; i < frames; i++) {
        const uint32_t tNow = now + (uint32_t)i * STEP_MS;
        if (!tick(tNow)) { usage(); return 2; }
        // After the frame, so the tap lands on something just drawn:
        // backgroundTap() hit-tests published positions and ignores anything
        // that has not been refreshed in the last few frames.
        for (int k = 0; k < tapN; k++)
            if (taps[k].f == i) tapAt(taps[k].x, taps[k].y, tNow);
    }

    // Capture runs on from where the warm-up left off, so a sequence is
    // continuous motion rather than N restarts of the same instant. The
    // warm-up is the expensive part (~2ms/frame) and it's paid once, so
    // asking for 45 frames costs barely more than asking for one.
    FILE* rawOut = nullptr;
    if (!rawPath.empty()) {
        rawOut = fopen(rawPath.c_str(), "wb");
        if (!rawOut) { fprintf(stderr, "failed to open %s\n", rawPath.c_str()); return 1; }
    }

    for (int s = 0; s < sequence; s++) {
        const uint32_t sNow = now + (uint32_t)(frames + s) * STEP_MS;
        if (gps) gpsFeed(sNow);
        tick(sNow);
        // --tap frame numbers run straight on through the capture, so a tap
        // can land on a frame you can actually look at afterwards.
        for (int k = 0; k < tapN; k++)
            if (taps[k].f == frames + s) tapAt(taps[k].x, taps[k].y, sNow);
        frame.pushSprite(0, 0);
        std::vector<uint8_t> rgb = toRgb888(tft.pixelsRGB565());

        if (rawOut) {
            // SQUACHSIM_RAWEVERY=n keeps one frame in n: a long film in a small file.
            static const int every = getenv("SQUACHSIM_RAWEVERY") ? atoi(getenv("SQUACHSIM_RAWEVERY")) : 1;
            if (every <= 1 || s % every == 0) fwrite(rgb.data(), 1, rgb.size(), rawOut);
            continue;
        }
        // Multi-frame PNG output gets an index suffix; a single frame
        // keeps the exact path asked for.
        std::string path = outPath;
        if (sequence > 1) {
            std::string stem = outPath, ext = ".png";
            size_t dot = outPath.rfind('.');
            if (dot != std::string::npos) { stem = outPath.substr(0, dot); ext = outPath.substr(dot); }
            char buf[16];
            snprintf(buf, sizeof(buf), "_%04d", s);
            path = stem + buf + ext;
        }
        if (!PngWriter::write(path.c_str(), W, H, rgb.data())) {
            fprintf(stderr, "failed to write %s\n", path.c_str());
            if (rawOut) fclose(rawOut);
            return 1;
        }
    }

    if (rawOut) {
        fclose(rawOut);
        // The GUI reads geometry off this line rather than assuming.
        printf("raw %dx%d rgb888 frames=%d -> %s\n", W, H, sequence, rawPath.c_str());
    } else if (sequence > 1) {
        printf("rendered '%s' -> %d frames (%dx%d, %d warm-up frames)\n",
               screen.c_str(), sequence, W, H, frames);
    } else {
        printf("rendered '%s' -> %s (%dx%d, %d warm-up frames)\n",
               screen.c_str(), outPath.c_str(), W, H, frames);
    }
    return 0;
}
