// UberWatch -- the public half of the key that signs firmware.
//
// An update over WiFi is installed only when its signature verifies against this
// key (ota_core.h). The private half is never in this repository: it is the
// OTA_SIGNING_KEY secret that the release workflow signs with, and the owner's own
// copy somewhere safe.
//
// A public key is safe to publish. What matters is that this one and that secret
// are a PAIR: signed with anything else, every board refuses the image. The
// release workflow checks that they are before it publishes.
//
// tools/New-OtaKey.ps1 makes the pair and writes this file. Changing the key later
// is not quick: a board trusts only the key it was built with, so a new one
// reaches it over USB, or in an update signed with the old one.
#pragma once

#define OTA_KEY_SET 1
#define OTA_PUBKEY_IS_TEST 0

// Uncompressed P-256 point: 0x04, X (32 bytes), Y (32). All zeros is no key: nothing verifies.
static const unsigned char OTA_PUBKEY_POINT[65] = {
    0x04, 0xF9, 0x6C, 0x06, 0x8C, 0xC2, 0xD8, 0x12, 0xCB, 0x0D, 0x84, 0x38, 0x9C,
    0x36, 0x0D, 0x1A, 0x46, 0xCE, 0xEF, 0x59, 0x91, 0xA6, 0xA0, 0xD5, 0x80, 0x4E,
    0xDD, 0x98, 0xB4, 0x8C, 0x1E, 0x45, 0x39, 0xB2, 0xF1, 0xF9, 0x84, 0x8E, 0xE6,
    0xC0, 0x85, 0xD9, 0x40, 0x44, 0xC4, 0xB6, 0xE1, 0xE9, 0x00, 0xEB, 0x8B, 0xDC,
    0x4D, 0xED, 0xEC, 0x65, 0xEA, 0x75, 0x7E, 0xBC, 0x22, 0x47, 0x78, 0x7D, 0xF9,
};
