// UberWatch -- where new firmware may come from.
//
// USB, and WiFi from UberWatch's own update page (uw_ota.h). Never SquachWatch's
// release site: it would put stock SquachWatch back on the board, so nothing here
// asks it, not at boot, not from Settings, not when a squad member says there is
// an update. That updater is UW_UPDATES below, and it stays off.
#pragma once
#include "ota_pubkey.h"

// Updates over WiFi: the board the update page has a build for, once the owner
// has made a signing key. The picture renderer draws the button either way.
#if defined(CYD32C) && OTA_KEY_SET
#define UW_OTA 1
#else
#define UW_OTA 0
#endif
#if UW_OTA || !defined(ESP32)
#define UW_OTA_UI 1
#else
#define UW_OTA_UI 0
#endif

// The original's updater, for a site and key of your own: put the public key in
// include/ota_pubkey.h, sign with its other half (tools/), host the files over
// plain HTTP, and build with
//   -DUW_UPDATE_URL='"http://your.site/"'
#ifdef UW_UPDATE_URL
#define UW_UPDATES 1
#define OTA_WIFI_BASE UW_UPDATE_URL
#else
#define UW_UPDATES 0
#define OTA_WIFI_BASE "http://updates.invalid/"
#endif
