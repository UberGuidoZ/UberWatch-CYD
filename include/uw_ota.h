// UberWatch -- updates over WiFi, from UberWatch's own update page.
//
// The original's updater (ota_wifi.h) downloads over plain HTTP on a running
// board. This one is smaller and works the other way round: UPDATE OVER WIFI
// restarts the board, and the whole job is done in setup(), before Bluetooth and
// the frame buffer exist. There is room for HTTPS then, so the page can stay
// HTTPS only, and there is nothing running to get in its way.
//
// WHAT MAKES IT SAFE is ota_core.h, unchanged: the new firmware goes in the
// spare slot, it must be signed with the owner's key for this very board and not
// be older than what runs, and it has to run for 30 seconds or the board goes
// back to the one before. HTTPS is only the road here: the certificate is not
// checked, because the signature is, and a board in a drawer for three years must
// not lose its updates to an expired certificate.
//
// The key: include/ota_pubkey.h has the public half. Until the owner has made
// one (tools/New-OtaKey.ps1) OTA_KEY_SET is 0 and none of this is built in.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "updates.h"

namespace UwOta {

enum class Step : uint8_t { JOINING, LOOKING, DOWNLOADING, CHECKING, INSTALLED, NEWEST, STOPPED };
struct View {
    Step        step = Step::JOINING;
    uint8_t     percent = 0;
    const char* version = "";      // the one being fetched
    const char* why = "";          // STOPPED: in a few words
};

#if UW_OTA
void request();                    // do it at the next start
bool takeRequest();                // once: asked for before this start?
// The job itself, in setup(). Returns only when nothing was installed.
void run(void (*draw)(const View&));
// At a start with WiFi up anyway for the clock: once a day, is there a newer one?
void arm();
// The newest version the page has spoken of, "" for none yet.
const char* heardOf(char* out, size_t n);
#endif

}  // namespace UwOta
