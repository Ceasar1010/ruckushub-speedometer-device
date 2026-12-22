# Changelog

## Unreleased (develop, firmware 1.3.0-dev)

- Nothing new since v1.1.0 yet: Dev is the same as Stable.

## v1.1.0 — official release (22 Dec 2026)

Branch `main`, tag `v1.1.0`. Build guide: `docs/RuckusHub-Speedometer-Build-Guide-v1.1.0.pdf`.
Install from the USB update page (Stable). Everything in v1.1.0-pre.1 (below: ride
recording, Wi-Fi, RuckusHub linking and upload, Bike, Auto off, Night theme), road-tested by
the owner for two weeks of daily riding, plus:

- **Network name:** on Wi-Fi the speedometer now shows in the router's device list as
  **RuckusHub-Speedo-XXXX**, where XXXX is the end of its MAC address (the same 4 characters
  as its set-up network). Also shown at the bottom of the GPS & device info page.
- **Case:** RST and BOOT are now **flex tabs** built into the case wall (a U-shaped slot
  with a bump inside that presses the board's switch; press the raised dot), moved 1.6 mm
  toward the back to line up with the switches. No holes, no paperclip.

## v1.1.0-pre.1 — pre-release (30 Nov 2026)

Branch `release/v1.1.0-pre`, tag `v1.1.0-pre.1`. Build guide:
`docs/RuckusHub-Speedometer-Build-Guide-v1.1.0-pre.1.pdf`. Install from the USB update page
(Beta). Needs RuckusHub 3.35-A26 or later (live) for linking and uploads.

- **Rides are recorded** in the board's own memory (no SD card): start by themselves when
  you ride, speed and elevation once a second (never your position), end after 5 minutes
  stopped. Red dot by the battery while recording. New info page **Rides**.
- **Wi-Fi:** Settings → Wi-Fi → hold Set up, then join the speedometer's own network on
  your phone and pick your home Wi-Fi. Wi-Fi signal icon next to the satellites.
- **RuckusHub:** Settings → RuckusHub → hold Link, type the code at ruckushub.me/link.
  Choose the bike before riding (Settings → Bike, from your garage, or No bike). Finished
  rides upload by themselves over home Wi-Fi when you're stopped.
- Fix: Wi-Fi set-up closed itself right after showing the network name (clock read
  before the network scan made the 10-minute limit look already used up).
- Fix: Wi-Fi set-up still switched itself off. While it scanned for networks (a few
  seconds) the page showed "NOT SET" again, and holding again (or a touch hiccup during
  a long hold) pressed the button that had become "Stop". Now it shows "Starting Wi-Fi
  set-up...", the button says "Wait" until the network is up, and after any round button
  fires, new holds are ignored for 2.5 s.
- Satellites and the Wi-Fi icon sit together in the centre, a little lower, with a
  smaller icon, so they no longer touch the dial numbers.
- **Auto off** (settings): turns off after 5, 7 (default), 10, 15 or 30 minutes stopped
  and untouched, or Never. "Turning off in 30 s" first; any touch keeps it on. Not while
  setting up Wi-Fi, linking or uploading.
- **Night theme** (settings): the Auto theme switches to Night at sunset or 1, 2 (default)
  or 3 hours after it, until sunrise. Sunset is worked out from the GPS date and position
  (the position is only used for this, never saved).

## v1.0.0 — first official release (30 Nov 2026)

Branch `main`, tag `v1.0.0`. Build guide: `docs/RuckusHub-Speedometer-Build-Guide-v1.0.0.pdf`.
Install from the USB update page (Stable) or with Arduino IDE. Same features as the
v0.2.0-pre.1 pre-release (prepared on `release/v0.2.0-pre`, never published), which the
owner tested on the device through the Dev builds. Changes since v0.1.0-pre.1:

- **Speed Test layout** (Layout: Dial → Digits → Speed Test): speed to two decimals
  (##.##) straight from each 10 Hz GPS reading, and a MAX ##.## that a single-reading
  spike can't set (middle of the last three readings). **Double-tap** to reset MAX.
- **Info screens:** swipe left from the speedometer (no hold). Swipe between pages;
  swipe right from the first page goes back. Current speed shown at the bottom.
  - **Trip:** distance, moving time, average moving speed, max speed, elevation climbed.
    Hold 2 s to reset the trip.
  - **Performance:** best and last 0–30 / 0–60 mph (0–50 / 0–100 km/h), timed
    automatically from a stop (stop 1 s, then go); all-time max.
  - **GPS & device:** satellites and fix, update rate and HDOP, heading, GPS clock (UTC),
    battery voltage and %, firmware version.
- "Stop to open settings" only appears when you hold the screen while moving, so swiping
  to the info screens while riding doesn't trigger it.
- **USB update page:** update from Chrome or Edge over USB-C, choosing Stable, Beta or Dev,
  without Arduino IDE. GitHub now builds the firmware files and attaches them to releases.
- **Battery % is more honest.** It used to read the charging voltage as if the battery were
  resting, so it showed about 95 % when the battery was only around half charged. Now:
  a proper LiPo voltage table; charging is detected (voltage jumps up when plugged in,
  drops when unplugged, or rises steadily) and shows the lightning bolt; while charging
  about 0.1 V is taken off before working out %, it stops at 99 % until the battery has
  sat at full voltage for 20 minutes, and the number moves smoothly. The Power page says
  "Charging", "Charged" or "On battery" with the voltage. `BAT_CAL` in the code can correct
  the voltage reading against a multimeter.

## v0.1.0-pre.1 — first pre-release (29 Nov 2026)

Branch `release/v0.1.0-pre`, tag `v0.1.0-pre.1`. Build guide:
`docs/RuckusHub-Speedometer-Build-Guide-v0.1.0-pre.1.pdf`. Firmware: `firmware/speedometer/`.

**Hardware:** Waveshare ESP32-S3-Touch-AMOLED-1.43, Beitian BE-880 GPS (u-blox M10),
3.7 V 1000 mAh 803040 LiPo. USB-C power only; keeps running on battery.

**Firmware features**
- Dial layout: 270° arc gauge (green / amber / red by fraction of the top speed), smooth
  (anti-aliased) arcs with soft ends, glow in the amber/red zones (pulse in red), big
  speed number (4 updates/s, 0 below 1 mph), ticks and numbers, satellites, battery,
  trip max (needs a speed held 0.5 s) with a marker on the arc, smoothed elevation.
- Digits layout: one huge number coloured by zone.
- Barlow Condensed text, anti-aliased (generated by `firmware/tools/make_aa_fonts.py`).
- GPS at 10 Hz (u-blox CFG-VALSET), baud found automatically, "Searching" state.
- Settings: hold 2 s (stopped), swipe (wraps), tap, hold buttons; pages Units, Gauge top
  speed (incl. Auto), Layout, Trip max, Brightness (incl. Auto from GPS time of day),
  Elevation, Theme (Black, Red, Orange, Gold, Green, Blue, Purple, Teal, Night, Auto),
  Power. Closes after 10 s or when riding (held 5 mph for 2 s). Saved in flash.
- Power: off from settings; wake with BOOT or by plugging in USB (battery-voltage check
  every 10 s while off); low-battery warning and automatic shutdown; GPS backup mode.
- Start-up screen with version, dial sweep.
- Screen: TE-synchronised, 80 MHz QSPI, picture sent from core 0 while core 1 draws.

**Case v2 (round puck):** tub, carrier plate, lid (M3 Allen screws into heat-set
inserts, AMPS 30 × 38 M4 mount inserts), TPU screen and lid gaskets, USB-C opening,
BOOT/RST holes, vent. Not yet fully test-fitted.

**Not included yet:** ride recording, Bluetooth / phone app, RuckusHub upload, slope.
