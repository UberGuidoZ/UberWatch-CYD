# UberWatch

**The [UberGuidoZ](https://uberguidoz.com/) edition of SquachWatch-CYD: a surveillance-device detector for cheap ESP32 touch screens.**

UberWatch listens to the WiFi and Bluetooth around it and flags the known
wireless signatures of Flock Safety cameras, Axon body cameras, recording
glasses, card skimmers, AirTags, drones, plate readers and pentest hardware. It
runs standalone on a bare board: no PC, no extras, just USB power.

<p align="center">
  <img src="docs/screens.png" width="880" alt="Nine UberWatch screens in red and black: the boot screen with the hooded figure, the home screen, an alert, HUNT, the log, the mode menu, the spectrum, human sensing and the desk clock">
</p>

**New to it, or giving one away?** Print the [one-page quick guide](docs/UberWatch-Quick-Guide.pdf): the
buttons, the first start and what to do about an alert.

## What is different from SquachWatch

| Removed | Kept |
|---|---|
| The mascot, outfits, pets, visitors and speech bubbles | Every detection type and signature |
| NEWSROOM, the news feed and the film player | Alerts, LOG, SCAN, HUNT, WATCH, IGNORE, SNOOZE, INFO |
| Bingo, the dex, the field journal, unlocks and mini games | UberMesh (it still talks to stock SquachWatch boards) |
| Animated backgrounds, alert skins, color themes | Desk clock, live log, spectrum, human sensing, wardriving, SD logging |
| Updates from squachwatch.com, over WiFi or Bluetooth | PIN lock, duress PIN, privacy mode, power saver |

- **Colors:** Settings > SCREEN > COLORS steps through UBERGUIDOZ (red on
  black), NIGHT RED and DAYLIGHT. LOOK in the spectrum steps the same setting.
- **Settings survive.** The storage names on the board are unchanged, so a board
  that ran SquachWatch keeps its settings, UberMesh phrase, PIN and ignore list, as
  long as you flash the parts separately (see below).
- **SD card files** now start with `uberwatch-`. The files SquachWatch wrote
  stay on the card but are not read, and settings saves made by it are not
  offered.

## What it detects

| Type | What | How |
|---|---|---|
| `FLOCK` | Flock Safety ALPR cameras | 32 WiFi OUI prefixes + `flock-` and bare `Flock` SSIDs + BLE names (Flock, Penguin, Pigvision, a bare ten-digit battery serial) + company ID `0x09C8` + Flock's own BLE service UUID + the two factory-default addresses of a not-yet-set-up Flock radio |
| `AXON` | Axon body cameras, TASERs, LE equipment, and other police body and in-car video (BodyWorn, VIEVU, PRO-VISION, Zepcam, Digital Barriers) | WiFi OUI + SSID prefixes `AB2-`/`AB3-`/`AB4-`/`AXON-` |
| `META` | Camera glasses - Ray-Ban Meta, Snap Spectacles | BLE service UUID `0xFD5F` + Meta / Luxottica / Snap company IDs + Snap's own WiFi OUI |
| `SKIMMER` | Bluetooth card skimmers (HC-05/06/03, RN42, BT04-A) | BLE advertised-name match + SPP UUID `0x1101` + 3 OUI |
| `RAVEN` | Raven gunshot detector | BLE service UUIDs `0x3100`, `0x3200`, `0x3300`, `0x3400` and `0x3500`, and ShotSpotter's own WiFi OUI |
| `AIRTAG` | Apple AirTag / Find My trackers, set up or not | Company ID `0x004C` + the Find My bits that say tag, not iPhone, Mac or AirPods |
| `DRONE` | Remote ID drones, and police and military drones (Teal, Shield AI) | Teal and Shield AI WiFi OUI; Remote ID in a BLE advert's service data (`0xFFFA`) in a WiFi beacon's vendor element (the standard one or Parrot's own), or in a WiFi NAN broadcast, then the ASTM F3411 message **decoded** - aircraft position, altitude, serial, and the operator's location |
| `ALPR` | Plate readers and traffic cameras: Motorola Solutions, Genetec, Carmen, Redflex | WiFi OUI (Motorola, Genetec, Carmen ANPR, Redflex) |
| `CAMERA` | Generic / covert IP cameras, action and 360° cameras | WiFi OUI (Wyze, Amazon, Tuya, Verkada, Avigilon, Axis, Dahua, EZVIZ, Insta360, …) + Verkada's, GoPro's and Insta360's Bluetooth IDs and Axis's company ID |
| `SAMSUNG_TAG` | Samsung Galaxy SmartTag / SmartTag+ | BLE service UUID `0xFD5A` |
| `GOOGLE_TAG` | Google Find My Device trackers (Chipolo, Pebblebee, Moto Tag) | BLE service UUID `0xFEAA`, and flags that say tag, not Android phone |
| `PHONE` | iPhones, iPads, Macs, AirPods, Find My headphones and Android phones, when they send a finder network's signal: most are just somebody's own, but one left in a bag or a car can be followed like a tag | Apple's Find My message with the bits that say phone, computer or earbuds; Google's Find Hub frame with flags that say phone |
| `TILE` | Tile BLE trackers | BLE service UUID `0xFEED` / `0xFEEC` |
| `RING` | Ring doorbells / cameras | 15 WiFi OUI (Ring LLC's registered block + Amazon's) |
| `DEAUTH` | WiFi deauthentication floods | Rate-detected burst, not a signature: 12 deauth or disassociation frames in 3 s from one transmitter, or 6 of them to the broadcast address, or 24 broadcast ones from any mix of senders (a tool spoofing many networks at once) |
| `EVILTWIN` | Rogue / spoofed access points | One SSID beaconing from two different makers' hardware that disagree about encryption |
| `IBEACON` | Retail proximity beacons | Exact Apple header `4C 00 02 15` - **off by default**, see below |
| `MY ALERT` | WiFi networks whose names match your own patterns | Settings → ALERTS → MY ALERTS; see [Alert controls](#alert-controls) |
| `HACKER` | Flipper Zero, Pwnagotchi, WiFi Pineapple (renamed or not), ESP deauthers, wardrivers (WardriveESP, GhostESP, Piglet), a Biscuit, a nyanBOX | Flipper Zero's service UUIDs `0x3081`–`0x3083` and its name (not Flipper's company ID or OUI, which the BUSY Bar desk sign uses); the Pwnagotchi's own beacon payload; the nyanBOX's own Bluetooth service ID; `Pineapple_` and `pwned` SSIDs; one radio using four or more network names |
| `LISTENER` | Smart speakers with microphones (Sonos, HomePod; Echo and Google speakers only while being set up) | 15 Sonos WiFi OUI, Sonos company ID `0x05A7` and UUID `0xFE07`, a HomePod's "Hey Siri" block, the `GoogleHome` setup hotspot - **off by default**, see below. PLAUD AI voice recorders (company ID `0x0FB2` + their OUI) have a **RECORDER** switch of their own, **on by default** |
| `LORAWAN` | A LoRaWAN operator's network in range (a utility's meters, city sensors, The Things Network) | LoRa boards only, with LORA set to LORAWAN: the DevAddr prefix of a data frame, looked up in the LoRa Alliance NetID registry. One alert per operator, not per device |

### Confidence is per signature, not per type

Every hardware prefix in the firmware was checked against the IEEE registry
rather than against other detectors. Of 97 rows: **33 High, 4 Medium, 60
Low** at the time; today, with everything added since, it is 338 rows:
**180 High, 94 Medium, 64 Low**.

That grading matters most on `FLOCK`, where exactly **one** of 32 prefixes is
registered to Flock Safety and the rest are the generic chip and module
makers' blocks they build on (Espressif, Liteon, Silicon Labs and friends) -
real evidence, shared with every dev board on earth.
`ALERT FILTER` is a minimum-confidence gate, so setting it to High keeps a
passing ESP32 in the log without taking over the screen.

The audit also removed `00:0E:58`, which sat here for eleven releases
labelled "Vigilant" and is registered to **Sonos**. Every speaker in range
was being logged as a plate reader. It is back now as what it is: a Sonos,
under `LISTENER`.

`IBEACON` ships switched off - not a judgement about importance, one about
volume. One shop can put more beacons in range than this device would
otherwise see all week. It is one tap away in `WHAT TO DETECT`.

`LISTENER` ships switched off too: a speaker on your own kitchen counter is
not news. ROOM CHECK, under MODE, listens for them while it runs. Voice recorders are the
exception: RECORDER is its own row in `WHAT TO DETECT` and starts on, since
nobody leaves one running in a room by accident. The main screen counts it
under CAMERAS, MICS, because that is the question in a strange room: what in
here is recording? Sonos is
certain as the maker and likely as a microphone (a few Sonos models have
none). A HomePod shows only when someone near it says "Hey Siri", and then
it is certain. An Echo or a Google speaker on the room's WiFi looks like any
other Amazon or Google device, so it shows only in setup mode.

## Build and flash

The main target is the **3.2" capacitive ESP32-2432S032C**, environment `cyd32c`:

```sh
pio run -e cyd32c -t upload
```

Every other board of the original still has its environment in
[platformio.ini](platformio.ini) (`cyd-fast`, `cyd-ili9341`, `freenove32`,
`cyd35-fast`, `tdeck-plus` and so on); see [docs/BUILD.md](docs/BUILD.md). They
share this code but have not been tried in this edition.

**The easy way:** plug the board in and open the
[update page](https://uberguidoz.github.io/UberWatch-CYD/) in Chrome, Edge or Firefox on a
computer. It puts the newest release on the board and keeps your settings, with nothing
to install or type. It works for the first install too.

The same files are on the
[Releases](https://github.com/UberGuidoZ/UberWatch-CYD/releases/latest) page, to write
with [esptool](https://github.com/espressif/esptool) instead:

```sh
# Everything in one file. This also erases the settings on the board.
esptool.py --chip esp32 --baud 921600 write_flash 0x0 uberwatch-cyd32c-full.bin

# Or in parts, which keeps them.
esptool.py --chip esp32 --baud 921600 write_flash 0x1000 uberwatch-cyd32c-bootloader.bin 0x8000 uberwatch-cyd32c-partitions.bin 0xe000 uberwatch-cyd32c-boot_app0.bin 0x10000 uberwatch-cyd32c-firmware.bin
```

If it does not connect, hold **BOOT** while plugging in the cable. The first
start asks for five taps to line up the touch, then checks the screen's colors. The serial console runs at 2,000,000 baud on
the CYDs; `HELP` lists the commands.

### Updates

**Over WiFi**, on the ESP32-2432S032C: Settings > SYSTEM > FIRMWARE > **UPDATE OVER WIFI**. It
needs a network saved under Settings > WIFI. The board restarts, downloads the newest version from the
[update page](https://uberguidoz.github.io/UberWatch-CYD/), and restarts again: a minute or two, with
your settings kept. Keep it plugged in, and leave it on for 30 seconds afterwards.

- Only firmware signed by UberGuidoZ for this board is installed, and never an older version.
- The version you had stays on the board. If the new one does not start, the board goes back to it by
  itself, and GO BACK TO on the same page does it by hand.
- Once a day, at a start that sets the clock over WiFi, the board also asks that page whether there is a
  newer version. It only tells you. Settings > SYSTEM > **UPDATE CHECK** turns that off.

**Over USB**, for every version and the first install: the [update page](https://uberguidoz.github.io/UberWatch-CYD/) on a
computer. The UPDATER button shows its address, and SOURCE a QR code for this page.

Nothing comes from the original's update site: it would put stock SquachWatch back on the board.

**For a fork of your own:** make a key with [tools/New-OtaKey.ps1](tools/New-OtaKey.ps1), put the private half in
your repository's `OTA_SIGNING_KEY` secret, and change the addresses in `src/uw_ota.cpp`. Each release is then
signed by itself ([tools/sign_release.py](tools/sign_release.py)).

## Case

A printable red and black case for the ESP32-2432S032C, with PWR, BOOT and RESET
buttons, a window for the status light, and room for a speaker and a battery, is in
[enclosure/DIYmalls-ESP32-2432S032C-I](enclosure/DIYmalls-ESP32-2432S032C-I/README.md).

| Front | Back |
|---|---|
| ![The front of the UberWatch case, black with the name in white down the left and a white window for the status light](enclosure/DIYmalls-ESP32-2432S032C-I/preview_front.png) | ![The UberWatch case from behind, with the logo and name](enclosure/DIYmalls-ESP32-2432S032C-I/preview_assembly_back.png) |

There are also cases from the original project for the
[Freenove ESP32-S3 2.8"](enclosure/freenove-s3-28/README.md) and the
[Waveshare ESP32-C5 2.8"](enclosure/waveshare-c5-28/README.md).

## Modes

**MODE**, bottom right, picks the screen. The two radio tools need the
whole radio, so **nothing is detected while one is open**; each says so and asks first.
Detection carries on in the rest.

- **SUMMARY**: counts by kind and the latest catches.
- **LIVE LOG**: every device in a sortable list, with a graph of how busy the air is.
- **DESK CLOCK**: a big clock, a focus timer, and an alert when something turns up. The
  gear opens CLOCK SETTINGS (also in Settings > TOOLS): 12 or 24 hour, time zone and
  CLOCK SYNC. **DESK ALERT**, in Settings > TOOLS, picks how much of the clock an alert
  covers: CARD, BIG CARD or FULL SCREEN. Police gear always gets the full screen.
- **ROOM CHECK**: for a hotel or a rental. Press START and walk around slowly for two
  minutes. It counts the cameras, microphones and trackers it hears, including smart
  speakers, which are off the rest of the time, and then lists them with the strongest
  first. Tap one to HUNT it; BACK brings the list again. No alert cards come up while it
  is open. Strong means near, but signals pass through walls, so a far one is often next
  door. **It cannot hear a camera that is off, wired, or only records to a card**, so
  NOTHING HEARD does not mean nothing is there. If a radio was off during the check, it says
  NOT COMPLETE.
- **FIELD GUIDE**: every kind of device it can catch, with what it is, where to look, how sure
  the match is and what to do, and how many this board has heard. Start with ALERTS, which
  explains the words on a card. Handy for anyone new to the board; it works offline.
- **RADIO TOOLS**:
  - **SPECTRUM** shows the 2.4 GHz band. It opens on SCANNER, with a heatmap and a
    guess at what each signal is; MODE switches to BUG SWEEP, for walking a signal
    down. LOOK changes the colors.
  - **HUMAN SENSING** shows movement seen in the WiFi between the board and your
    router, so it needs a saved network. It is ready about a second after it joins.
    The banner says **MOVEMENT!**, **JUST MOVED** (within 15 seconds), **SITTING STILL**
    (somebody still seems to be there; the hardest one, and it can be wrong) or
    **ALL QUIET**, with when it last saw somebody and for how long. It cannot tell
    where somebody is, or how many there are. If a fan or a curtain sets it off, press
    CALIBRATE (CALIB upright) and leave the room, or keep still, for ten seconds.

### The buttons

On the ESP32-2432S032C:

| Button | What it does |
|---|---|
| BOOT, short press | Pocket mode: the screen goes off and detection carries on. Press again to light it; touch does not |
| BOOT, held | CHARGE MODE: the screen and radios rest so the battery fills faster. **Nothing is detected.** Any press of BOOT ends it, or tap the screen twice, a second apart |
| RST | Restarts the board |
| PWR, held about 10 seconds | Turns the board off, on battery. The power chip sets that time, not the firmware |
| PWR, short press | Turns it back on |

PWR is the small button beside the battery socket, marked SWT on the board. It works the battery's power chip
directly, not the firmware, so BOOT cannot wake a board that PWR turned off, and on
USB the board stays on. BOOT does nothing while SPECTRUM is open.

For a quicker way, **Settings > SYSTEM > SLEEP** turns the screen, radios and light off at
once. BOOT or RST wakes it. Nothing is detected, and it still uses a little battery, so
hold PWR instead when you put the board away.

## Police gear

Body cameras, Flock cameras, plate readers and gunshot sensors get an alert that is
hard to miss: the whole screen in red and blue for two and a half seconds, then a card
that stays for 30 seconds. While it is up the screen is at full brightness (not at
night) and the status light goes red and blue; the sound comes again after ten and
twenty seconds. Close the card and a strip stays along the top of the home screen for
as long as the gear is heard. Low-confidence matches do not get this card.

## Alert controls

A detector that cries wolf gets switched off, so there are a few ways to
tell it what you care about. Apart from WHAT TO DETECT, none of these stop
anything being scanned, counted or logged; they only decide what takes over
the screen.

| Control | Where | What it does |
|---|---|---|
| **IGNORE** | The alert card, or a LOG row | That one device never raises an alert again. It is still logged. Settings → ALERTS → IGNORED lists them all, with REMOVE to undo it, and under them whatever is snoozed, with the time left and a WAKE button |
| **SNOOZE** | The alert card | The same, for a while: tap it and pick 10 MIN, 30 MIN, 1 HOUR or 4 HOURS from the chips that come up |
| **CARDS FOR** | Settings → ALERTS: ALL ALERTS, ONLY NEW | ALL ALERTS (the default): a device that leaves and comes back gets its card again. ONLY NEW: one card for each device, and after that it only comes and goes in the LOG. Police gear, your watch list and a tracker that has come along with you still get a card each time |
| **QUIET AT HOME** | Settings → ALERTS: OFF, ON | ON: at home, a device the board has heard there on three different days goes in the LOG without a card or a sound. Anything else still gets its card, and so do police gear, your watch list, MY ALERTS, WiFi attacks and a tracker that has come along with you, known or not. Home is wherever it hears a WiFi network you saved under WIFI, and it counts days by the clock, so it needs both. Away from home nothing changes. Trackers like AirTags change their address, so a neighbor's can still come up |
| **AUTO SNOOZE** | Settings → ALERTS: OFF, AFTER 5, AFTER 10 | After that many alerts a device has to come 7 dB closer than it ever has before it may interrupt again. Its allowance comes back after half an hour. |
| **ALERT FILTER** | Settings → ALERTS: ALL, MED+, HIGH ONLY | The lowest confidence allowed to take over the screen |
| **WHAT TO DETECT** | Settings → ALERTS | Whole detection types on or off. An off type is dropped, not logged. IBEACON and LISTENER start off; RECORDER starts on |
| **MY ALERTS** | Settings → ALERTS | Up to eight WiFi names of your own to alert on, each with an optional label for the alert card. Plain text catches names that start with it; `*` stands for anything and `?` for one character, so `veh*` catches `veh912` and `veh9??` catches `veh901`. Patterns need at least two fixed characters. A duress wipe clears the list |
| **Watch list** | WATCH on the alert card, or tap a LOG row for its card, then WATCH | When that device turns up you get **LOCKED ON**: a radar scope with its signal and whether it is getting closer, which stays until you tap it. A watched device always gets through AUTO SNOOZE and spam floods. To stop, press STOP WATCH on its card. **WATCH LIST** in Settings → ALERTS holds up to eight: pick one to HUNT, NAME or REMOVE it, or tap it again to choose its alerts (COMES BACK, LEAVES, MOVES CLOSER). **ADD BY ADDRESS** there takes a WiFi or Bluetooth address you type in, for a device the board has not met yet. An empty list shows one made-up row, SAMPLE1, until you add a real device |
| **RING** | RING on a tracker's alert card, or tap its LOG row for the card | On the S3 and C5 boards, for an AirTag, Samsung, Google or Tile tracker: the board connects for a few seconds and asks it to play its sound, then says how it went (RINGING, NO ANSWER, NO SOUND or IT SAID NO). Trackers only beep for strangers while they are away from their owner's phone, so one sitting next to its owner will usually say no. The idea came from JBoHack and Hedge |
| **HUNT** | HUNT on the alert card (a tracker's card opened from LOG has it in SNOOZE's place, next to RING), or open a LOG row or hold a SCAN result and tap HUNT there | Walk a device down. A big signal reading in dBm with a word beside it: CLOSER, FARTHER, STEADY, IN REACH or NO SIGNAL, how much it changed over the last few seconds, a strength bar, and the last minute as a graph. The board stays on that device's WiFi channel and the screen doesn't dim. On boards with a speaker, CLICKS ticks faster and higher as you get closer. BACK leaves the hunt running, and the HUNT tag at the top of the main screen shows it is; STOP ends it, and so does the **HUNTING** card in Settings → ALERTS. A phone changes its Bluetooth address every 15 minutes or so: when the one you are hunting goes quiet and a new one of its kind turns up, the board asks whether to follow it |
| **Phone labels** | SCAN → BLE | Devices that give no name are labelled from their broadcast when it says what they are: (iPhone?), (Android?), (Samsung?), (AirPods?), (Apple). Best guesses, hence the question marks. iPhones never broadcast their own name over Bluetooth |
| **Spam floods** | Automatic | A storm of fake tags (piles of addresses heard for a moment and never again) gets one alert, headed SPAM FLOOD with the number of fakes, then quiet logging until it dies down |
| **HEADS-UP** | Settings → UBERMESH | Serious catches from the boards in your UberMesh arrive as a banner; see [UberMesh](#ubermesh) |

## UberMesh

UberMesh is the original's SquachMesh under a new name. Boards in range can swap
short encrypted messages and pass on serious catches over Bluetooth. **It is off by default, and turning TRANSMIT on makes the board
trackable**, which the screen in front of it says. Settings > UBERMESH sets the
board's name and the shared five-word phrase; ADD TO UBERMESH shares the phrase with
a board next to you. The protocol is unchanged, so both editions
can be in one UberMesh. Appearance fields are sent as zero.

## Security and privacy

**Settings → SYSTEM → SECURITY** puts a PIN on the board: 4, 6 or 8 digits, with
LOCK AT BOOT, AUTO-LOCK (when the screen sleeps, or after 1 to 30 idle
minutes), ALERTS LOCKED (what an alert shows while locked: FULL, TYPE ONLY
or NONE) and WIPE AFTER 10 wrong guesses. LOCK AT BOOT starts on when you
set your first PIN, so pressing reset or pulling the cable does not unlock
the board. It says plainly what it is for: people at the table, not someone
with a USB cable.

A **DURESS PIN** is a second PIN of the same length. Typed at the lock
screen, it erases the UberMesh phrase and messages, the ignore list, the saved
WiFi passwords, the list of devices seen on several days, the LoRa DM keys
and the names heard on LoRa, and the log (in flash and on the SD card, and
the watch's GPS log), then restarts quietly, with the status light dark and no splash, and
comes back unlocked on the main screen. To anyone watching, it was an
unlock.

**PRIVACY MODE** (Settings → SYSTEM) is for filming and screenshots:
addresses show as `AA:BB:CC:XX:XX:XX`, and device and network names are cut
to three characters. It changes the screen only; nothing stored changes.

## Sound

The ESP32-2432S032C has an amplifier on GPIO26 but no speaker. Plug a small
8 ohm, 1 to 2 W speaker with a 2-pin 1.25 mm plug (JST 1.25 / PicoBlade) into
the 2-pin speaker socket. Which way round does not matter. Do not connect
either wire to ground, headphones or another amplifier.

Then turn it on in **Settings > ALERTS > SOUND**: ALERTS or ALL, a volume, a set
of sounds (CLASSIC to start with), a pick for each kind of alert, and the limits below.
It is off by default. In HUNT it ticks faster as you get closer.

| Limit | What it does |
|---|---|
| **HOW OFTEN** | CALM (the default): each kind of device sounds once, then rests for two minutes, with at least eight seconds between sounds; odds and ends (beacons, smart speakers) stay silent. RARE: drones and hacking gear only. EVERY ONE: every alert card. Whichever you pick, police gear, skimmers, hacking gear, camera glasses, MY ALERTS and a tracker that has come along with you are not held back, unless the match is a weak one |
| **SOUND FOR** | ALL ALERTS (the default): a device that comes back sounds again. ONLY NEW: a device sounds the first time its alert comes up, and not again until it has dropped out of the LOG or the board restarts. A tracker that has come along with you, and your watch list, still sound. Phones and tags change their address now and then, which can make one new again |
| **STAY QUIET** | NEVER (the default). AT NIGHT: nothing from 11 pm to 5 am, once the clock is set. DIM: nothing while the screen is dimmed or off, so a short press of BOOT (pocket mode) mutes the board. NIGHT + DIM: both |
| **WATCH LIST** | QUIET TOO (the default): a device on your watch list keeps to STAY QUIET like the rest. ALWAYS: it sounds anyway |

Sounds go with the alert cards that come up by themselves, so a device that is ignored,
snoozed or below ALERT FILTER is silent too. Taps in the SOUND menu always play, even
when alerts would not. To test the speaker, send `SOUND 0` over the serial console.

## What it transmits

Detection only listens on WiFi. What does go out:

- **Bluetooth scan requests**, to ask a device for its name, while the room is quiet.
- **CLOCK SYNC**, a few seconds on your saved WiFi at boot to set the clock. Only
  with a saved network; Settings > TOOLS > CLOCK SETTINGS turns it off.
- **UPDATE CHECK**, once a day after that: asks the update page which version is newest. Like any
  website, the page sees your internet address; the board sends nothing about itself or what it heard. Settings > SYSTEM turns it off, and nothing installs by itself.
- **UPDATE OVER WIFI**, when you press it.
- **UberMesh**, only with TRANSMIT on.
- **HUMAN SENSING**, which pings your router while its screen is on.
- **WiGLE uploads and LoRa**, only on boards that have them and only when you turn them on.

## Wardriving

With a microSD card in the board, every detection also goes in a daily `uberwatch-` log on it. Open
those files in the [log viewer](https://uberguidoz.github.io/UberWatch-CYD/logs.html) to see what was heard, when
and how often, and to search it. The page reads them on your computer and sends nothing.

Boards with a GPS have a WARDRIVE page that writes WiGLE files to the SD card (or
to flash on the watch). A 2.8" or 3.5" CYD finds a GPS module wired to it by itself, and
shows the page once it has heard one (see [PINOUT](docs/PINOUT.md)). Upload the `wigle-*.csv` files at
[wigle.net](https://wigle.net/). Boards that can upload by themselves need the
"Encoded for use" value from [wigle.net/account](https://wigle.net/account), sent
once over the USB serial console:

```
WIGLEKEY <encoded for use>
```

## SquachWatch's SD card extras

SquachWatch has two downloads for its SD card that UberWatch leaves out. They need SquachWatch on a board it
supports for them, so they do not open here, but they are worth a look:

- **[Its FIELD GUIDE](https://github.com/skizzophrenic/SquachWatch-CYD/blob/master/docs/FAQ.md#whats-the-field-guide)**:
  an offline book for when you are in a jam, 13 MB in one file. Trouble outdoors, at home or with the car, bad
  weather, knots, finding north, and phrases in twelve languages, with the source named on each page. It comes with
  SquachWatch v2.0, which was not out yet on January 1, 2027. UberWatch's own FIELD GUIDE is a different thing: it explains the devices it can catch.
- **[The movie packs](https://github.com/skizzophrenic/SquachWatch-CYD/blob/master/docs/FAQ.md#movies-and-games-from-an-sd-card)**:
  short films and pick-a-path games for its NEWSROOM, about 800 MB, or 670 MB for the HD one.

They are TalkingSasquach's work, so questions about them go to that project.

## Development

`version.txt` holds the version every build is stamped with; raise its last number
for each build.

To publish one, write what changed in `.github/release-notes/<version>.md`, commit and
push, then push a tag that is exactly what `version.txt` says. GitHub builds the files
and makes the release, then puts it on the [update page](https://uberguidoz.github.io/UberWatch-CYD/).
To fix its text later, edit that file, not the release page.

The update page is in `web/`, and `.github/workflows/pages.yml` publishes it. In a fork,
turn it on once: Settings > Pages > Source: GitHub Actions.

`make -C test` runs the host tests. `make -C sim` builds an emulator that draws the
real screens on a PC ([sim/README.md](sim/README.md)), and `sim/fit_check.sh`
checks that no text runs off any screen size.

## License

**GNU General Public License v3.0 (GPL-3.0)**, the same as the original. See
[LICENSE](LICENSE). If you hand out a build, the source has to be available too.

## Credits

**Based on [SquachWatch](https://github.com/skizzophrenic/SquachWatch-CYD) from
[TalkingSasquach](https://github.com/skizzophrenic)**, with the mascot, the games
and the news taken out and UberGuidoZ's colors put on. The detection engine, the
signature tables, the radio code and the board ports are that project's work and
its contributors'. If you want the fun version, go there.

The original's own credits, for the parts that are still here:

- Flock Safety OUI research, and the Flock and Raven signatures added in
  v1.24.0: [@NitekryDPaul](https://x.com/NitekryDPaul),
  DeFlockJoplin, [`colonelpanichacks/flock-you`](https://github.com/colonelpanichacks/flock-you)
  (MIT).
- Axon / skimmer / SSID prefix data: compiled with assistance from
  Gemini (Google), expanded against public sources.
- 178 camera and glasses makers' OUIs, four camera company IDs and the
  HeyCyan glasses UUID: based on MaxIntel Scout by Ned Walsch,
  maxintel.org (MIT).
- Signatures added in v1.54.0 (police video, plate and traffic cameras,
  Verkada and Axis Bluetooth, Teal and Shield AI drones, Snap, GoPro,
  Insta360, PLAUD, wardrivers): identifiers from the open detectors listed
  in [docs/DETECTIONS.md](docs/DETECTIONS.md), including
  [OUI-SPY](https://github.com/colonelpanichacks) by **colonelpanichacks**,
  checked against the IEEE and Bluetooth SIG registries. Wardriver
  detection was asked for by **bakerandrewc** (#202).
- Seeed Studio Wio Tracker L2 Pro port (PR #170): **valleytechsolutions**.
- CHARGE MODE's battery gauge and voltage (PR #168): **MisterLotto**.
- LCDwiki ES3N28P build, and the silent-touch fix for the Freenove S3
  builds (PR #178): **kevinelliott**.
- AirTag manufacturer-data format: public Apple FindMy spec. The first AirTag
  payload check came from [nyanBOX](https://github.com/jbohack/nyanBOX)
  by **jbohack** (MIT). Telling a tag from a phone follows
  [AirGuard](https://github.com/seemoo-lab/AirGuard) by **seemoo-lab**.
- The karma attack check and the SD log that keeps every row: **SteamWolfAU**.
- RING, making a tracker play its sound: the idea came from **JBoHack**
  and **Hedge**. The sound commands are the ones
  [AirGuard](https://github.com/seemoo-lab/AirGuard) (seemoo-lab) documents.
- AWOK 2.4" board port (ESP32-Marauder V6.1 hardware): **bkbroiler**,
  who did the actual pin-mapping and shared-bus touch-calibration work
  that made this board possible.
- Elecrow CrowPanel Advance 7.0 port, the ESP32-S3 WiFi fix that keeps the
  S3 boards from waking up deaf, and the LoRa radio driver and every decoder
  on the T-Watches: **DH5DAX**.
- RockBase NM-CYD-C5 port, and its 5 GHz scanning: **quietradio**.
- GPS and wardriving to the SD card on the CYD, and the SD log's dates
  (PR #46): **jotra7**. The Marauder V8 wardrives with it.
- The Marauder V8 itself, and the Marauder project it comes from:
  **justcallmekoko**. HUMAN SENSING got going on
  [ESP32Marauder](https://github.com/justcallmekoko/ESP32Marauder)'s
  CsiMotionModel (MIT), which still runs it on the Tab5.
- SPECTRUM's raw radio capture: from
  [ESP-SDR](https://github.com/ESPARGOS/esp-sdr) by **ESPARGOS**
  (GPL-3.0-or-later).
- Freenove ESP32-S3 Display 2.8" port: **greasy-electronics**.
- Freenove 3.2" pin work: **DevOpsDAdams**.
- 3.5" capacitive (ESP32-3248S035C) build: **VV-B0Y**.
- Waveshare ESP32-C5-Touch-LCD-2.8 port: **bobsdinner-cell**.
- Waveshare ESP32-C5-Touch-LCD-3.5 port and its LC76G GPS: **slickrick773**.
- The E32R28T build with its battery reading: **phreakmonkey**.
- Meshtastic channels with 32-byte keys: **rbales79**. The Meshtastic Turbo
  presets: **Bandicoot**.
- The emulator building on macOS, and its incremental build: **aroth**.
- Testing every single build, boot loops and green skies included: **Houdini**.
- Bug reports that found real bugs: **rrahmani** (Remote ID never caught a
  real drone; photos and a diagnosis of the 3.5" drawing half its screen
  twice), **bradshapiro59** (phantom Flock alerts from garbage Bluetooth
  names; Bluetooth addresses printed back to front) and **philchamp51**
  (that same 3.5" bug).
