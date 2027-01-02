# FAQ

What UberWatch is, what it removed and what it sends over the air are in the
[README](../README.md). Signatures, their sources and their confidence are in
[DETECTIONS.md](DETECTIONS.md).

## An alert popped up. Now what?

One signature matched one device. The card says what it is, how strong the signal
is, whether it has been moving with you, and what to do about it.

- **HUNT**: a hot and cold meter to walk it down. On S3 and C5 boards a tracker
  also has **RING**, which asks it to play its sound.
- **WATCH**: full-screen notice whenever that device comes back. **STOP WATCH** ends it.
- **SNOOZE**: quiet about this device for 10 minutes to 4 hours.
- **IGNORE**: never alert on it again. Still logged. Undo under Settings > ALERTS > IGNORED.
- **INFO**: what it is and why it matched.

New to all this? Start with the [one-page quick guide](UberWatch-Quick-Guide.pdf). MODE > **FIELD GUIDE** explains every kind of device it can catch, before
one turns up.

Police gear has a card of its own, in red and blue, with **GOT IT**, **HUNT** and
**SNOOZE**. For the other buttons, open the same device from the LOG.

**FOLLOWING YOU** is the one to take seriously: heard at three or more of your
stops over at least fifteen minutes.

**Too many alerts?** Settings > ALERTS has CARDS FOR (ONLY NEW: one card for each device), QUIET AT HOME (no cards
at home for what the board has heard there on three days), AUTO SNOOZE, ALERT FILTER (minimum
confidence) and WHAT TO DETECT (whole types on or off).

## How do I check a hotel room?

MODE > **ROOM CHECK**. Walk around for two minutes, near the shelves, clocks and outlets,
then tap anything on the list to HUNT it. A camera that is off, wired, or only records to a
card sends nothing to hear, so look around as well: a lens shines back at a flashlight.

## Can I look back at what it heard?

The LOG button has the recent ones. For more, leave a microSD card in the board, then put the card
in a computer and open its `uberwatch-` files in the
[log viewer](https://uberguidoz.github.io/UberWatch-CYD/logs.html). It shows what was heard, when and how
often. The files stay on your computer. Set the clock on the board, or its entries have no date.

## Is it ever wrong?

Yes. Many signatures are a manufacturer's address prefix, and that manufacturer
also sells to other people. Each match carries a confidence, and ALERT FILTER set
to HIGH ONLY keeps the weak ones in the LOG without taking over the screen.

**Why does it alert on phones and AirPods?** iPhones, iPads, Macs, AirPods and some
Android phones send the same kind of signal a tag does, and their owner can look up
where they are. So one left in your bag or car can be used like a tag. They show up as
what they are, never as AIRTAG. Most are just people nearby: **AUTO SNOOZE** cuts the
repeats, and PHONE under Settings > ALERTS > WHAT TO DETECT switches them off.
Apple's signal does not say whether it is an iPhone, an iPad or a Mac.

**NOT SET UP on an AirTag** means nobody has linked it to a phone: it is new, or it
was reset. It can't follow anyone until somebody sets it up.

## Why does an alert say MET BEFORE, and a name like VERN?

The board has heard that same device on three or more different days, so it gave it a
made-up name that is easier to remember than an address. It is a real device near you,
often a neighbor's doorbell or camera, and the name says nothing about whose it is. The
card shows how many days it has been heard. It is not on your watch list unless you put
it there. Settings > SYSTEM > RESET STATS clears the names, along with the counts.

## An alert comes up, but there is no sound

Look in Settings > ALERTS > SOUND. The taps there always play, so a sample you can hear
only proves the speaker works.

- **SOUNDS** is OFF on a new board, and after flashing the single full file. Set it to ALERTS.
- **HOW OFTEN** starts on CALM: each kind of device sounds once, then rests for two
  minutes. EVERY ONE plays for every alert card.
- **SOUND FOR** on ONLY NEW keeps a device that comes back silent. ALL ALERTS plays each time.
- **STAY QUIET** should be NEVER if you want sounds at night and with the screen off too.
- **WATCH LIST** on QUIET TOO keeps watched devices to STAY QUIET as well. ALWAYS lets them through.
- **PICK EACH SOUND** can silence one kind on its own.

Up to v1.56.31-Uber there was no STAY QUIET: the board was always silent from 11 pm to
5 am and while the screen was dimmed, and for any device already in the LOG.

## How do I update it?

**Over WiFi**, from v1.56.47-Uber on: save your network under Settings > WIFI, then Settings > SYSTEM >
FIRMWARE > UPDATE OVER WIFI. It restarts twice and takes a minute or two. If it says NOT UPDATED, nothing
was changed, and the line under it says why. Hotel WiFi that wants you to sign in will not work; a phone's
hotspot will.

**Over USB:** on the 3.2" ESP32-2432S032C, plug it in and open the
[update page](https://uberguidoz.github.io/UberWatch-CYD/) in Chrome, Edge or Firefox on a
computer. Your settings stay, unless you choose to erase them. If it cannot find or reach
the board, the page lists what to try.

## The screen is white, or the colors are wrong

- **Solid white after flashing a 2.8" CYD:** that batch has the other display
  driver. Try `cyd` instead of `cyd-fast`, then `cyd-ili9341`.
- **Blue where red should be, or a negative:** Settings > SCREEN > CHECK COLORS,
  then tap INVERT and ORDER until they match. It also runs on the first start.

## Taps land in the wrong place

Settings > SYSTEM > CALIBRATE TOUCH, on the second page. If the screen is too far off to get there,
restart and hold a finger anywhere on the glass while it offers to reset the
touch calibration. Most boards ask for the five taps
once, the first time they start.

## What does it store?

- **On the board:** settings, the ignore and watch lists, saved WiFi passwords,
  the UberMesh phrase, and the last 1,800 or so sightings.
- **On a microSD card, if there is one:** a daily `uberwatch-` log of every detection, new or back again, and a copy
  of the settings without passwords, keys or the PIN.

Settings > SYSTEM > SECURITY sets a PIN, a duress PIN that wipes the board quietly, and a
wipe after ten wrong tries. It keeps out somebody who picks the board up, not
somebody with a USB cable and time: the flash can be read directly.

**Selling it, or giving it away?** Use **Erase everything first** on the
[update page](https://uberguidoz.github.io/UberWatch-CYD/), and take the microSD card out.

## It crashed

Type `CRASH` in a serial window (2,000,000 baud on the CYDs) for the lines to put
in a [report](https://github.com/UberGuidoZ/UberWatch-CYD/issues).
Settings > SYSTEM > DIAGNOSTICS has the rest.
