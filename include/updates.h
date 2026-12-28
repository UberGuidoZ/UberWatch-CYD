// UberWatch -- where new firmware may come from.
//
// USB only, as this repository ships. SquachWatch's own release site and its
// signing key would put stock SquachWatch back on the board, so nothing here
// asks for either: not at boot, not from Settings, not when a squad member
// says there is an update.
//
// To run updates of your own: put your public key in include/ota_pubkey.h, sign
// with its other half (tools/), host the files over plain HTTP, and build with
//   -DUW_UPDATE_URL='"http://your.site/"'
#pragma once
#ifdef UW_UPDATE_URL
#define UW_UPDATES 1
#define OTA_WIFI_BASE UW_UPDATE_URL
#else
#define UW_UPDATES 0
#define OTA_WIFI_BASE "http://updates.invalid/"
#endif
