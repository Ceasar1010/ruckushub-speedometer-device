# RuckusHub Speedometer device: project notes

A GPS speedometer for motorcycles and scooters (Ruckus, Grom, minis), built on a
round AMOLED ESP32-S3 board. Part of the RuckusHub ecosystem: rides recorded on the
device end up on https://ruckushub.me through the Speedometer phone app.

Status (Nov 2026): parts ordered (BE-880 GPS). Board and GPS specs recorded from the listings. Interface approved, with themes and elevation. Case version 2 (round) drawn from the specs,
not yet checked against the real parts. No firmware yet.

---

## Parts

| Part | What | Notes |
| --- | --- | --- |
| Board | **Waveshare ESP32-S3-Touch-AMOLED-1.43** | ESP32-S3R8 (WiFi, Bluetooth 5 LE), 16 MB flash, 8 MB PSRAM. 1.43" round AMOLED, 466 × 466, QSPI. Capacitive touch (I2C, with interrupt). QMI8658 6-axis IMU. PCF85063 RTC (SH1.0 RTC battery header). TF (microSD) slot. MX1.25 Li-ion battery header with charging. USB-C. RST and BOOT buttons. UART and I2C SH1.0 4-pin connectors (2 cables included). 2 × 14-pin 1.27 mm headers. |
| GPS | **Beitian BE-880** (DIYmalls listing, Nov 2026; replaces the earlier BN-220 plan) | u-blox **M10** (M10050). **28 × 28 × 11 mm**. **Needs 3.6–5.5 V (typical 5 V)**, not 3.3 V. Up to 18 Hz. Full specs and pinout under "Hardware specs" below. Has a compass we don't use. |
| Battery | **3.7 V 1000 mAh 803040 1S LiPo with protection board**, "Micro JST 1.25" 2-pin plug | **Measured 42.3 × 30.0 × 7.7 mm** including the protection-board end (wires leave from that end). Its white 2-pin plug is the same family as the board's BAT socket (owner checked they fit, 29 Nov 2026). **Polarity still to check by eye before plugging in:** with the board's BAT label above the socket, + is on the right; the red wire must land on that side. The seller's photo shows a 103450 2000 mAh cell; order the 1000 mAh option. Plug in the photo: **left = – (black), right = + (red)**, open side facing you. Check against the + mark on the board before plugging in. |

Earlier option, not used: Waveshare ESP32-S3-Touch-LCD-1.28 (240 × 240 LCD). The
AMOLED board won: brighter in sun, bigger, a ready UART connector, SD card, more PSRAM.

Earlier GPS plan, replaced: Beitian BN-220 (u-blox M8, 22 × 20 × 6 mm, 3.3 V). The BE-880
is bigger and needs 5 V, but has the newer M10 chip (faster fix, better speed accuracy).

---

## Hardware specs (from the seller listings, Nov 2026)

Source pictures are saved in `docs/specs/`. These are the makers' drawings, read off phone
screenshots: **check the key ones with calipers and a multimeter when the parts arrive.**

### Board: Waveshare ESP32-S3-Touch-AMOLED-1.43 (`docs/specs/board-*.png`)

**The board is round**, the size of its round display.

| | Value (from the drawing, mm) |
| --- | --- |
| Outside diameter (display module) | **Ø 46.00** |
| Visible screen area | **Ø 36.75** |
| Mounting holes | **4 × M2** ("M2.00-H4"), on the back of the PCB |
| Hole spacing, top pair | 28.50 (the 31.50 line is the outside of the holes or a second pair; confirm) |
| Hole spacing, bottom pair | 32.50 |
| Vertical hole positions | 15.25 and 11.60 above centre, 11.50 below centre (as drawn; confirm) |
| Thickness | 6.20 (glass + display + PCB) + 4.00 (parts and connectors on the back) ≈ **10.2 total**; front lip steps 0.70 and 1.10 |

Display: 1.43" AMOLED, 466 × 466, 16.7 M colours, **350 cd/m² brightness**, contrast
60000:1, QSPI, driver **SH8601 / CO5300**, touch controller **FT3168** (I2C).
350 cd/m² is moderate for direct sun: AMOLED contrast helps, but the Black and
high-contrast themes will read best on a sunny day.

Parts on the board (numbered list in the picture, the part visible): 1 ESP32-S3R8,
2 16 MB flash, 3 QMI8658 IMU, PCF85063 RTC, 9 charge LED (CHG), 10 USB-C, 11 power LED (PWR),
12 UART 4-pin connector; also the BAT connector (top left), RTC battery connector,
I2C 4-pin connector (bottom left), RST and BOOT buttons (right edge), an antenna
connector near the top right.

**Pin headers (2 × 7 each), as printed in the pinout picture:**

| Left header | | Right header | |
| --- | --- | --- | --- |
| GPIO0 | GPIO1 | GPIO45 | 3V3 |
| GPIO7 | GPIO2 | GPIO46 | TXD |
| GPIO17 | GPIO3 | GPIO41 | RXD |
| GPIO18 | GPIO5 | GPIO40 | GND |
| GND | GPIO6 | GPIO39 | SDA |
| **5V** | USB_N | GPIO38 | SCL |
| BAT | USB_P | GPIO18 (as printed; check) | 3V3 |

**Fixed connections on the board:**

| Part | Pins |
| --- | --- |
| QMI8658 IMU | SDA GPIO47, SCL GPIO48, INT GPIO8 |
| PCF85063 RTC | SDA GPIO47, SCL GPIO48 (same I2C bus as the IMU), INT GPIO15 |
| Micro SD (SPI) | CS GPIO38, MOSI GPIO39, MISO GPIO40, CLK GPIO41 |

Things this tells us:
- **GPIO38–41 on the right header are the SD card's pins.** Don't use them for anything
  else; we use the SD card for ride recording.
- GPIO0 is the BOOT button (backup settings button).
- Native USB (USB_N / USB_P on the header), so the UART connector is free for the GPS.
- **A 5V pin (printed VBUS on the board) and a BAT pin are on the left header.** VBUS feeds
  the USB-sense divider; BAT powers the GPS (see "Power and auto-off").
- Free GPIOs that can wake from deep sleep (0–21) for the USB-sense pin: GPIO1, 2, 3,
  5, 6, 7, 16, 17 (BAT/VBUS header; the board prints IO16 where the listing says GPIO18).
- Still unknown: which GPIO numbers the UART connector's TXD/RXD use, the I2C
  connector's pins, and the display/touch pins (Waveshare wiki or demo code).

### Board: what the real board shows (owner's photos, 29 Nov 2026)

Photos in `docs/photos/board-*.jpg`. These override the listing where they differ.

- **Orientation:** the photos have USB-C at the top; the listing's pinout picture has it
  at the bottom (rotated 180°). The case uses the listing's orientation: seen from the
  back, USB-C at the bottom.
- **Mounting holes: 4 threaded brass inserts (M2)**, threads visible in the close-up.
  So the board screws straight to the carrier with M2 screws, no nuts.
- **USB-C receptacle: 8.94 mm wide** (caliper). Its opening faces straight out past the
  board's edge.
- **UART plug** (4-pin SH1.0, printed "UATR"), pin order from the latch end:
  **GND, 3V3, TXD, RXD.** Next to the PWR LED, beside USB-C.
- **I2C plug** (4-pin), on the other side of USB-C next to the CHG LED: **GND, 3V3, SDA, SCL.**
- **Header with BAT, VBUS, GND** (the listing's "left header"): printed labels, outer row
  **BAT, VBUS, GND, IO16, IO17, IO7, IO0**; inner row **DP, DN, IO6, IO5, IO3, IO2, IO1**.
  The listing's "5V" is printed **VBUS**, and its second "GPIO18" looks like **IO16** on
  the board (small print; check).
- **Other header:** outer row 3V3, SCL, SDA, GND, RXD, TXD, 3V3; inner row IO18, IO38,
  IO39, IO40, IO41, IO46, IO45 (matches the listing).
- Both headers are **female sockets, 1.27 mm pitch** (listing). Wires need a 1.27 mm male
  pin strip soldered to them, plugged in and glued.
- **BAT plug:** printed **− and +** beside it. With USB-C at the top (as in the photos) the
  BAT plug is lower right, **− on the left, + on the right**. Compare with the battery's
  plug before connecting.
- **RTC battery header** (2-pin, +/− printed) near the I2C plug: for an optional backup
  coin cell; not needed.
- **BOOT and RST** are side-press buttons on the edge, between the UART plug and the
  bottom hole (photo orientation). Measured from the photo, seen from the back with USB-C
  at the bottom: **RST about 23° above the right side, BOOT about 23° below it.**
- u.FL antenna socket (for an external WiFi/BT antenna) near RST. Not needed.
- **Total thickness: 11.34 mm** (caliper), screen glass to the tallest part on the back,
  about 1.1 mm more than the listing's 6.2 + 4.0. The case now allows 6.2 + 5.2.
- **Hole spacing, the pair away from USB-C: 31.10 mm** across the outside of the two brass
  inserts (caliper), so about **28 mm centre to centre**, matching the listing's 28.5 / 31.5.
  (An earlier estimate from a slanted photo, 33–35 mm, was wrong.)
- I2C plug close-up: GND at the end next to the mounting hole, then 3V3, SDA, SCL toward
  the CHG LED. One mounting hole (beside the I2C plug) has orange tape over it; peel it off.
- Still to measure: the bottom pair (beside USB-C, listing says 32.5), the top-to-bottom
  hole spacing, and the overall diameter (listing: 46.0).

**Considered and dropped (29 Nov 2026): powering through the VBUS header pin.** The USB-C opening
faces straight out at the board's edge, so any plug, even a right-angle one, needs about
12–15 mm of room past the board edge. Instead:
The owner chose **USB-C only** for this version (see "Power and auto-off"). For the record:
- Feed the converter's 5 V into the header's **VBUS** and **GND** pins (soldered to a
  1.27 mm pin strip). VBUS is the board's USB 5 V line, so this works like plugging in
  USB (charges the battery, powers the board), and the same pin feeds the GPS and the
  USB-sense divider.
- Leave the USB-C port **only for programming**, reached through a hole in the case
  bottom with a rubber plug.
- Don't plug in a computer while the bike's converter is connected (two 5 V sources).
- To confirm: Waveshare's schematic or wiki says VBUS on the header is the USB 5 V input.

### Board: Waveshare's official files (29 Nov 2026)

From https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-1.43 (Apache 2.0). The
mechanical drawings, 3D model (STEP, for Solidcraft) and schematic are copied into
`docs/specs/waveshare/`. These are the authoritative numbers:

- **Mounting holes: 4 × M2, 31.50 × 23.10 mm centre to centre.** 31.50 runs across (left
  to right with USB-C at the bottom); 23.10 runs toward USB-C, split 11.50 (USB-C side)
  and 11.60 (far side) from the centre. The 28.50 / 32.50 figures in the listing are other
  features, not hole spacing. The case now uses 31.5 × 23.1.
- Display module Ø 46.00, visible area Ø 36.75; Waveshare's own case is Ø 48 × 12.3.
- **Pins (from the example code and schematic):**

| Function | GPIO |
| --- | --- |
| Display QSPI (SH8601 / CO5300) | CS 9, CLK 10, D0–D3 11–14, RST 21, **TE (tearing effect) 42**, no backlight pin |
| Touch FT3168 (I2C 0x38) | SDA 47, SCL 48 (shared with IMU and RTC) |
| IMU QMI8658 / RTC PCF85063 | SDA 47, SCL 48; IMU INT 8, RTC INT 15 |
| SD card | CS 38, MOSI 39, MISO 40, CLK 41 |
| **Battery voltage** | **GPIO4** (ADC1 channel 3), on-board divider: battery = reading × 3 |
| **UART plug (to the GPS)** | **TXD = GPIO43, RXD = GPIO44** (U0TXD / U0RXD) |
| BOOT button | GPIO0 |

- **No USB-detect pin on the board:** VBUS only feeds the charger. Detecting USB needs the
  external divider (dropped for now) or the software method in "Power and auto-off".

### GPS: Beitian BE-880 (`docs/specs/gps-be880-*.png`)

| | |
| --- | --- |
| Chip | u-blox **M10050** (M10) |
| Systems | GPS, BDS, Galileo, QZSS, SBAS |
| Size | **28 × 28 × 11 mm** (antenna 25 × 25); the connector sits on one edge |
| Supply | **DC 3.6–5.5 V, typical 5.0 V**, about 50 mA at 5 V |
| Signal level | TTL (the M10 itself is 3.3 V; check TX with a multimeter before connecting) |
| Baud rate | 4800–921600; **default 38400** in the spec table, the listing title says 115200. The firmware should try both. |
| Update rate | 0.25–18 Hz, default 1 Hz |
| Speed accuracy | **0.05 m/s** (about 0.1 mph) |
| Position accuracy | 1.5 m CEP (open sky) |
| Start time | cold 27 s, hot 1 s |
| Protocols | NMEA (RMC, VTG, GGA, GSA, GSV, GLL) and UBX |
| Compass | HMC5883L on SDA/SCL (not used: steel and magnets on a bike make it useless) |
| LEDs | blue TX (data), red PPS (flashes once it has a fix) |
| Backup | has a backup cell/capacitor (BT1) that keeps satellite data for a fast restart |
| Connector | 1.25 mm, 6 pin |

**The real module (owner's photos and calipers, 29 Nov 2026):**
- **28.2 mm across, 10.6 mm thick.** It's a stack of two boards: the top board carries
  the metal-shielded M10 receiver, the BT1 backup cell and the 6-pin plug; the white
  ceramic **antenna is on the other face**. Mount it **ceramic side up** (to the sky),
  shield and plug side down into the case.
- Labels beside the 6-pin plug, matching the table below: **C V R T G D**
  (C = SCL, V = VCC, R = RX, T = TX, G = GND, D = SDA), D at the PPS/TX LED end.
- The same six signals also come out on a row of **solder pads (C V R T G D)** next to the
  plug. **Solder the four wires (V, G, T, R) to these pads** instead of using the plug:
  nothing to shake loose on a bike. C and D stay empty.
- A small 4-pin plug on one edge links the two stacked boards; leave it alone.

**BE-880 pinout (6-pin connector, pin 1 at the PPS/TX LED end):**

| Pin | Name | Connect to |
| --- | --- | --- |
| 1 | SDA (compass) | nothing |
| 2 | GND | board GND |
| 3 | TX | board **RXD** |
| 4 | RX | board **TXD** |
| 5 | VCC (3.6–5.5 V) | board header **BAT** pin (not 3V3, not VBUS) |
| 6 | SCL (compass) | nothing |

**Wiring consequence:** the board's UART connector supplies **3.3 V, which is too low for
the BE-880**. Take the data wires (TX, RX, GND) to the UART connector, but power VCC from
the header's **BAT** pin (see "Power and auto-off"; full steps in `docs/wiring.html`).

---

## Measurements still needed (when the parts arrive)

- [x] Board dimension drawing and pinout pictures (from the listing; see "Hardware specs").
- [x] GPS: BE-880 drawing, specs and pinout (from the listing).
- [ ] Waveshare wiki or demo code: display QSPI and touch pins, UART connector TXD/RXD
      GPIO numbers, I2C connector pins.
- [ ] Calipers on the board: Ø 46.00, total thickness (~10.2), mounting hole positions,
      where USB-C, RST, BOOT, PWR, the SD slot and the BAT / UART / I2C plugs sit
      (angle around the circle and height from the back).
- [ ] Multimeter: the 5V header pin on USB vs on battery; BE-880 TX voltage when powered at 5 V.
- [x] Calipers on the battery (42.3 × 30.0) and the BE-880 (28.2 across, 10.6 thick).
- [x] Board total thickness 11.34; top hole pair 31.10 outside (about 28 centre to centre).
- [x] Battery thickness 7.74.
- [x] Hole pattern 31.5 × 23.1 (Waveshare drawing); diameter 46.0.
- [ ] Photos: both sides of the board, the BE-880, the battery plug next to the board's battery header.
- [ ] Handlebar size (7/8" or 1") if a bar clamp is wanted instead of a RAM ball.

---

## How it works

**Wiring diagram:** `docs/wiring.png` (picture) and `docs/wiring.html` (open in a browser;
includes the full connection list and pre-power checks). Also a private claude.ai artifact:
https://claude.ai/artifact/2zZrgXat8qBA5DrF7ApMHg

### GPS
- **BE-880**: data on the board's **UART SH1.0 connector** (GPS TX → board RXD, GPS RX →
  board TXD, GND), but **VCC from the 5V header pin** (it needs 3.6–5.5 V; the connector's
  3.3 V is too low). Compass SDA/SCL not connected. Solder and heat-shrink the joins
  (vibration). Go by the pin table, not wire colours.
- At every boot the firmware finds the GPS's baud rate (38400 per the spec table,
  115200 per the listing title; try both), then sends u-blox commands: **10 Hz** updates,
  **115200 baud**, only the NMEA sentences needed (RMC, GGA). Settings may not survive
  power-off, so they are sent each time (~0.5 s).
- Speed is GPS Doppler speed: the M10 is rated 0.05 m/s (about 0.1 mph) with a clear sky.
  No signal in tunnels. Cold start about 27 s; with its backup cell, hot start about 1 s.
- Elevation comes from the same GGA message (shown smoothed over ~3 s). Slope % is
  planned for the next version with a pressure sensor (BMP390 / DPS310 on I2C).

### Display behaviour
- Arc gauge eases toward each GPS reading every frame (~30 fps).
- Big number updates 4 times a second (readable at a glance).
- Under 1 mph shows 0 (GPS drift when stopped).
- "Searching for satellites" with `--` until there is a fix; satellite count at the top.
- Trip max shown at the bottom and as a white tick on the arc. Resets at the start of each ride.

### Power and auto-off
- **Decision (29 Nov 2026): USB-C is the only power input, and nothing is wired to the
  bike**, so the speedometer moves between bikes. Plug a normal USB-C cable into the
  board's own port, through an opening in the case bottom, from any 5 V source: the
  bike's USB socket (often switched by the key), a USB charger, or a power bank. The
  battery charges while it's plugged in.
- **Decision (29 Nov 2026): unplugged, it keeps running on the battery.** A **Power** page
  in settings turns it off (hold "Off" 2 s: saves the ride, GPS to sleep, screen off, deep
  sleep). **Press BOOT or plug in USB to turn it on.** A battery icon with % sits under the
  satellite count (lightning bolt while charging); "Battery low" at 10 %; at about 3 % it
  saves and turns off by itself. Battery % from the on-board divider on **GPIO4** (× 3).
- **GPS power comes from the header's BAT pin** (or, the same thing, spliced onto the battery's
  red wire; the header BAT pin and the battery socket's + are joined on the board)
  (battery voltage, 3.7–4.2 V, there with or without USB), not VBUS (dead when unplugged) and not 3V3 (too low for the BE-880).
  The GPS is then powered even when the speedometer is "off", so the code must put it in
  backup mode (UBX power-off command) before deep sleep; measure the drain once built.
- **Decision (29 Nov 2026): no USB-sense divider for now** (add later if needed). The board
  has no USB-detect pin, so **"plug in USB to turn it on" is done in software:** while off,
  the chip wakes on a timer (about every 10 s, for a few milliseconds), reads the battery
  voltage on GPIO4, and turns on if it has risen since power-off (the charger pushing it
  up). Limits: a few seconds' delay; if the battery is already full the charger may not
  raise the voltage, so press BOOT instead. BOOT always works. The charging icon also comes
  from the battery voltage trend.
- **Battery % (fixed 29 Nov 2026, develop):** the owner saw it reach 95 % "pretty fast" on
  the charger. Cause: % came from the voltage, and the charger lifts the voltage about
  0.1 V, so a half-full battery read nearly full. Now charging is detected from the voltage
  (jump up / drop / steady rise over 5 min), 0.1 V is taken off while charging, 100 % only
  after 20 min at 4.17 V+, and a standard LiPo table is used. It's still an estimate: the
  truest number is after a couple of minutes unplugged. To check: a multimeter on the BAT
  pin vs the voltage on the Power page; if they differ, set `BAT_CAL` = meter ÷ shown.
  A full charge of the 1000 mAh cell should take roughly 2–3 hours.
- If that proves unreliable, the fix is the 2-resistor divider from VBUS into a GPIO
  between 0 and 21 (IO16 is next to GND on the header):

  ```
  VBUS ── 100kΩ ──┬── IO16
                  │
                100kΩ
                  │
                 GND
  ```
- (Replaced: the earlier plan shut down 3 s after USB power went away.)
- Rides upload over home Wi-Fi while it's on (see Rides and RuckusHub).
- Deep sleep still draws a little (no hardware power switch on this board), about 1 mA or
  less: weeks of standby on 1000 mAh. Measure it once built.

### Battery safety
- Protected cell only. Mount out of direct sun. Foam padding, room to swell.
- LiPo shouldn't be charged above about 45 °C and degrades above about 60 °C.
  Check for swelling now and then; replace if puffy.

---

## Interface (approved, keep this design)

**Online simulator (30 Nov 2026):** https://ruckushub.me/device/speedometer shows
`simulator.html` from develop (published to gh-pages `…/simulator/` by the firmware
workflow on every change). Development page: not linked from RuckusHub, noindex.
`/device/…` is kept for future devices (owner plans a Ruckus tachometer on the same screen).

**Added 30 Nov 2026 (owner):** satellites + Wi-Fi icon centred together and lowered on the
Dial (y 124, battery 154; icon arcs 5.5/10/14.5) so they clear the dial numbers.
Settings **Night theme** (Auto theme → Night at sunset / +1 / +2 (default) / +3 h until
sunrise; real sunset from GPS date + position, position kept in memory only) and
**Auto off** (Never / 5 / 7 (default) / 10 / 15 / 30 min stopped and untouched, 30 s
warning, not during Wi-Fi set-up, linking or upload). Page order: Units, Gauge, Layout,
Trip max, Brightness, Elevation, Theme, Night theme, Bike, Wi-Fi, RuckusHub, Auto off, Power.

The approved design is `simulator.html` (open it in any browser). Also published as a
private claude.ai artifact: https://claude.ai/artifact/FRTJarm7fC5Xtjw7jcF2M4

- Black AMOLED background. Arc gauge 270° (from bottom-left, clockwise), track #1d1f22,
  outer radius 226 / inner 200 px on the 466 px screen.
- Arc colour by fraction of top speed: green #2fe07a below 60 %, amber #ffb020 to 85 %,
  red #ff3b30 above.
- Ticks every 10 (every 20 on a 160 scale); labels on the major ticks in grey #9b9ea5.
- Font: **Barlow Condensed** (bold for the speed, semibold for labels).
- Big speed number 172 px white, unit (MPH / KM/H) under it, satellites with a dot at the
  top (green = fix, amber = searching), "MAX nn" at the bottom.
- **Elevation** under MAX: a small mountain icon and the height, e.g. "1,230 FT"
  (feet with mph, metres with km/h). GPS height smoothed over ~3 s, rounded to 10 ft / 3 m.
  "-- FT" until there is a fix. Can be hidden in settings.
- **Themes** (background colours; colours listed in `simulator.html`, `THEMES`):
  - **Black** (default; best in sun, least power: AMOLED black pixels are off)
  - **Red, Orange, Gold, Green, Blue, Purple, Teal**: deep in the middle behind the
    number, full colour at the rim; white number, light tinted labels
  - (Dropped on 29 Nov 2026 because they looked bad on the real screen: Yellow and Hi-Viz,
    replaced by Gold and Teal; then White and Ruckus, removed.)
  - **Night**: everything in dim red
  - **Auto**: Black by day, Night after sunset (from GPS time and position)
  - The arc always sits on a dark band, so green / amber / red read on every colour.
- Power-off overlay: "Power off / Shutting down in 3 / Restore power to cancel".
- Boot screen: "RuckusHub" in RuckusHub orange (#ff6a13), "GPS" in green under it, then
  "Speedometer".

- **Extras (test 5, 29 Nov 2026):** smooth (anti-aliased) ticks, dots and rings; a glow
  just outside/inside the lit arc in the amber and red zones (stronger with speed, gentle
  1.5 Hz pulse in the red); start-up sweep (arc to full and back in 1.4 s, number
  following); **Layout** setting: **Dial** or **Digits** (one huge 250 px number coloured
  white / amber / red by zone, unit under it, "MAX nn   elevation" below); **Auto
  brightness** follows the GPS sun time: day full, dawn/dusk medium, night low.

### Settings screen
- Open: **press and hold the screen 2 s while stopped** (< 3 mph). A white ring fills.
  Moving: shows "Stop to open settings".
- **Swipe left/right** between pages; dots at the top. Pages **wrap around** (back from
  Units goes to Power, forward from Power goes to Units).
- Pages: **Units** (tap: MPH / KM/H) · **Gauge top speed** (tap: 40, 60, 80, 100, 120, 160,
  Auto; Auto picks the next scale above the all-time max × 1.15, 60 if none yet) ·
  **Layout** (tap: Dial / Digits) ·
  **Trip max** (hold the Reset button 1.5 s, red ring fills) · **Brightness** (tap: Auto, Low,
  Medium, High) · **Elevation** (tap: Show / Hide) · **Theme** (tap through the themes above) ·
  **Power** (battery %, charging or on battery; hold **Off** 2 s to turn off).
- Closes after 10 s untouched ("Closing in n" for the last 3 s), or when the bike moves.
- Settings saved in flash (NVS), kept through power-off.
- Gloves: BOOT button (GPIO0) as a backup (hold = open settings, press = next), reachable
  through a small hole with a rubber cap. Later: change settings from the phone app.

---

## Releases (30 Nov 2026)

- **v1.0.0** = the v0.2.0-pre.1 content (never published as a pre-release): on `main`.
- **v1.1.0-pre.1** = develop as of 30 Nov (rides, Wi-Fi, RuckusHub, Auto off, Night theme):
  branch `release/v1.1.0-pre`. `develop` continues as 1.2.0-dev.
- Both published by the owner on 30 Nov 2026; firmware + PDFs attached by the workflow.
  Update page: Stable 1.0.0, Beta 1.1.0-pre.1, Dev 1.2.0-dev. Stable/Beta pick the highest
  version number, so publishing order doesn't matter.

## Rides and RuckusHub

**v1.1.0 released (22 Dec 2026):** official, on `main` (Stable); develop continues as 1.3.0-dev.

**Decision (30 Nov 2026, owner): direct to RuckusHub over Wi-Fi, no SD card, no phone app.**
The bike is picked **before** riding (Settings → Bike), so there's nothing to do afterwards.
Replaces the earlier plan (option 3: SD card + Bluetooth through the phone app).
Built in firmware 0.3.0-dev; site side live in RuckusHub 3.35-A26.
Device tests: **Wi-Fi set-up works** (owner, 30 Nov 2026, build 43a177a, after two fixes:
the 10-minute timer wrapped around, and the scan gap + Stop button ended set-up).
Still to test: linking, bike choice, recording a ride, upload.
**Field use (22 Dec 2026, owner):** Dev 1.2.0-dev (network-name build, fc46945 and later) used daily for
about two weeks: "worked great, no issues".

**Recording** (`firmware/speedometer/rides.cpp`): starts by itself when riding (held over
5 mph for 2 s, GPS date known), one 8-byte sample a second (time, speed, elevation; never
the position) to the 9.9 MB `ffat` partition (first start formats it, a few seconds).
Ends after 5 minutes stopped (the stop is cut off) or at 4 hours (a new ride starts), and
on power-off. Rides under 60 s or 300 m are dropped. Flushed every 30 s; a ride cut off
by a power loss is finished at the next start. Keeps the last 30 uploaded rides and at
least 300 KB free (oldest uploaded go first). Red dot left of the battery = recording.

**Wi-Fi** (`net.cpp`): Settings → Wi-Fi → hold **Set up**: the device makes its own network
`RuckusHub-Speedo-XXXX` with an 8-digit password shown on screen; the phone joins, a page
opens (captive portal, or 192.168.4.1), pick the network, type the password, Save. Tap the
page to turn Wi-Fi on/off. While not connected it tries every 60 s (every 3 min while
riding), radio off in between; modem sleep when connected. Wi-Fi icon after the satellite
count: three arcs by signal, dim when not connected, green while uploading, hidden when off.

**Linking** (like a TV sign-in): Settings → RuckusHub → hold **Link** → the device shows a
code (`ACDE-FG23`) → rider types it at **ruckushub.me/link** while signed in → the device
gets its own key (same limited key as the phone app: garage bikes + save rides). Hold
**Unlink** 2 s to remove it; riders can also unlink at ruckushub.me/link. Site endpoints:
`POST /api/device/code`, `POST /api/device/token`, then `/api/app/me`, `/api/app/rides`,
`/api/app/disconnect` (see the ruckushub repo's CLAUDE.md, "Speedometer device").

**Network name (2 Dec 2026, owner):** hostname `RuckusHub-Speedo-XXXX`, XXXX = last 2 bytes of
the Wi-Fi station MAC (`esp_read_mac`, same as the set-up network's name); set with
`WiFi.setHostname` before every `WiFi.mode`. Shown on the GPS & device page. A future tach
would use `RuckusHub-Tach-XXXX`.

**Upload**: when linked, connected and not riding, each finished ride is sent (oldest
first) as RuckusHub's ride JSON (`isPublic: false`, title "Ride", bike = the one chosen
when the ride started, or none). 401 → link again; 400 → marked "refused", not retried;
network trouble → retry after 1 min, later every 10 min. HTTPS checked against the
ISRG / Google Trust roots in `root_cas.h`.

**Screens**: Settings pages Bike, Wi-Fi, RuckusHub (before Power). Info page **Rides**
(swipe left): recording time, last 4 rides with distance and sent/waiting, upload state.

RuckusHub limits (rides-api.ts): ride ≤ 4 h, ≤ 14,400 samples, speed ≤ 90 m/s,
distance ≤ 500 km, up to a year old. Rides are private on RuckusHub until the rider shares them.

To test on the device: set up Wi-Fi, link, pick a bike, ride over 1 minute, stop 5 minutes
(or turn it off), check the ride on ruckushub.me.

---

## Case

**RST/BOOT (30 Nov 2026, owner's photo of the first print):** the switches sat about
1.6 mm further back than the first holes (they are on the back of the PCB):
`button_z_from_pcb` = +0.8 (was -0.8). Owner then chose **flex tabs** over holes/buttons
(`button_style = "flex"`): a U-shaped slot (0.8 mm) cuts a 6.5 mm wide tongue in the wall,
thinned to 1.2 mm, joined at the screen end (prints upward from there), free end 4.5 mm past
the switch with a raised dot to press; inside it a bump (45° underside, no support) reaches to
0.3 mm from the switch (`btn_switch_out` 0.5 is a CHECK). The ring is cut away behind each
tongue. `button_style = "hole"` + `part = "buttons"` still make the separate plungers.

Version 2, **round puck**: `case/case.scad` (OpenSCAD, free). All sizes are numbers at the
top, taken from the makers' drawings; anything marked CHECK or PHOTO still needs calipers.
Previews: `case/preview-front.png`, `case/preview-back.png`, `case/preview-exploded.png`.
STL files for importing into other CAD tools (Solidcraft etc.): `case/stl/` (tub, carrier,
lid, and all three assembled; millimetres). `speedometer-case-fittest.stl` is just the
front 12 mm of the tub (screen window, board ring, RST/BOOT holes) for a quick fit print. Regenerate them after changing `case.scad`:
`openscad -o case/stl/speedometer-case-tub.stl -D 'part="tub"' case/case.scad` (same for
carrier, lid; `-D 'part="assembly"' -D show_parts=false` for the assembled one).
Full parts list: `case/PARTS.md`. TPU gaskets: `speedometer-case-screengasket.stl`,
`speedometer-case-lidgasket.stl`. Every part renders as a clean solid (checked by exporting STLs), but it is **not ready to
print** until the board and GPS are measured.

Three printed parts:
1. **Tub**: round front with the screen window (Ø 36.75 + an outward chamfer), a ring that
   centres the Ø 46 board, the GPS pod on top, 4 lid-screw ears at the back (45° undersides,
   no support needed), USB-C opening, vent, RST and BOOT access holes.
2. **Carrier plate**: a disc behind the board. The board screws to it through its own
   **4 × M2 holes** (short posts reach past the 4 mm of parts on the board's back). Notches
   for the right-angle USB-C plug (bottom), the GPS wires (top) and the battery wires (BAT,
   top left).
3. **Lid** (7 mm thick): gasket groove, 4 socket-head (Allen) **M3** screws into **M3 heat-set
   inserts** in the tub's ears, and the **AMPS pattern (30 × 38 mm)** as 4 **M4 heat-set
   inserts** facing out, so a RAM 1" ball base or bar clamp bolts straight on without
   opening the case.

**Hardware (owner has M3 screws and nuts, and a 3DZWMAN heat-set insert kit).**
The kit's rule for printed holes: hole diameter = its "D3", hole depth = insert length
+ 1 mm, plastic around it at least "W".

| Where | What | Hole in the print |
| --- | --- | --- |
| Tub ears (4) | M3 inserts, M3 × 4 × 4.2 | Ø 4.0, 5 deep, 1.6 wall (as drawn) |
| Lid → tub (4) | **M3 socket-head (Allen) screws, 8 mm** long (head sits in a pocket; 10 mm would bottom out in the insert hole) | Ø 3.4 through, flat-bottomed pocket Ø 6.2 × 3.4 deep for the head |
| Lid, mount (4) | M4 inserts, M4 × 5 × 5, from the outside face | Ø 4.7, 6 deep |
| Mount → lid (4) | M4 screws, length = mount base thickness + 4 mm | (in the insert) |
| Board → carrier (4) | **M2 screws, about 6 mm** (not in the kit: buy a few) | Ø 2.3 through, counterbore Ø 4.2 |

- Owner's screws are socket-head (Allen), not countersunk: the lid has flat-bottomed
  pockets (counterbores) so the heads sit just below the surface (29 Nov 2026).
- The board's M2 holes are drawn "M2.00-H4" and look like brass in the photo, so they are
  probably threaded. CHECK on the board. If they aren't threaded, there is likely no room
  for nuts between the board and the display; the fallback is to clamp the board's edge
  between the tub's centring ring and the carrier.
- M3 nuts: not needed in this version (spares).

Inside, front to back: TPU gasket ring, board (6.2 glass + PCB, 4.0 parts), carrier, foam,
battery, foam. The battery's diagonal (51.9 mm measured) sets the inside diameter (53.1 mm), not the
board.

- **GPS pod on top, antenna facing the sky**, only plastic (3 mm) above it. The BE-880 lies
  flat, bottom face just above the board's edge; 6 mm room beside it for its 6-pin plug.
  Never behind the battery or board (the battery foil and the board block GPS).
- The board's **USB-C is at the bottom**, and a **13 × 7.5 mm opening** in the case bottom
  lines up with it so a normal USB-C cable plugs straight in. Check the opening against
  the cable you'll use (its moulded plug body must slide in). Not waterproof while
  open: a rubber USB-C dust plug when unplugged; a cable with a sealed or magnetic
  USB-C plug is an option for riding in rain.
- RST (about 35° above right) and BOOT (about 30° below right), seen from the back, get
  4 mm access holes for a paperclip; plug with rubber caps. Angles judged from the photo.
- Pressure vent (M5, Gore-style) on the left side; it also lets a future pressure sensor
  (slope, next version) read outside air.
- Material: **ASA** (best in sun and heat), PETG second choice. **Not PLA** (softens
  around 55–60 °C). TPU for the gaskets.
- Inside: hot glue or silicone on the battery plug (no latch), foam around the battery,
  soldered and heat-shrunk GPS wires. Optional conformal coating.
- Size now: about **59 mm across (71 at the ears) × 68 mm tall (with the GPS pod) ×
  39 mm deep** including the 7 mm lid. The measured battery (42.3 mm long, 51.9 mm
  diagonal) sets the width. The tub's depth is set by the GPS (28 mm front to back).
- To check once the parts are here: board diameter and thickness, the 4 M2 hole positions
  (is 32.50 centre-to-centre?), whether the holes are threaded (else M2 nuts), RST/BOOT/USB
  angles, battery and BE-880 sizes, right-angle USB-C plug size.
- Ideas for later: a sun visor over the screen; a thinner version with the GPS in a
  separate pod on a cable.

Version 1 (square, placeholder sizes, BN-220 pod) is in the git history.

---

## Bench test log

- **29 Nov 2026, test 1 (`firmware/01_gps_battery_test`): passed.** Wired as in
  `docs/wiring.html` (GPS V on battery +, data on the UART plug, GPIO44/43). Uploaded with
  Arduino IDE 2.3, ESP32 package 4.0.0, "ESP32S3 Dev Module". The GPS was found and got a
  fix indoors by a window: **12 satellites**. Standing still it read **0.0–0.5 mph**
  (so the "under 1 mph shows 0" rule is needed) and elevation drifted **159–168 ft** over a
  few seconds (so the 3 s smoothing is needed). **Battery 4.15 V** on USB (reading on
  GPIO4 × 3 works).

- **29 Nov 2026, test 2 (`firmware/02_screen_test`): works.** Switched to ESP32 package
  3.3.12 (Waveshare's tested version), installed "GFX Library for Arduino" and "U8g2".
  The gauge from the simulator shows on the real screen with live GPS: fix, 12 satellites,
  elevation. (Upload hiccup: "COM9 busy" = the Serial Monitor holding the port; close it
  before uploading.) Results: **GPS 10 updates/s** (the 10 Hz command works), **16–17 frames/s**
  (to improve: redraw only what changes). The board's USB-C is on the screen's left in
  its natural orientation, so **SCREEN_ROTATION 1** makes it upright with USB-C at the
  bottom, as in the case. Trip max now needs a speed held for 0.5 s (GPS jitter of 2–3 mph
  while still had set it to 3).

- **29 Nov 2026, test 3 (`firmware/03_settings`): settings work.** Fixed on the way:
  settings closing at once (a clock-reading mix-up made "time since last touch" wrap
  around), indoor GPS jitter counting as "riding" (now: held 5 mph for 2 s), forgiving
  touch reads, tearing during swipes (TE sync on GPIO42 + 80 MHz screen link + pages
  that switch instantly). Owner tested hold-to-open, swiping, the 10 s auto-close: all
  good. Themes trimmed to Black, Red, Orange, Gold, Green, Blue, Purple, Teal, Night,
  Auto. Then confirmed by the owner: **power off, wake on BOOT, wake on USB plug-in
  (the software battery-voltage check works), settings kept through power-off,
  brightness, MPH/KM/H**. Not yet seen: battery low warning and empty shutdown.

- **29 Nov 2026, first road test (test 3 firmware, out of the case): passed.** Driven in a
  Jeep, lying on the centre console. Owner: "works great", lag "nominal and on point";
  the GPS held its satellites from the console (under the roof). Speed response with
  10 Hz GPS + arc easing + 4 Hz number feels right: keep these settings.

- **29 Nov 2026: owner's priority is the interface (look and performance); ride
  recording and the RuckusHub link are on hold.** Test 4 (`firmware/04_ui`): smooth
  Barlow Condensed text (4-bit anti-aliased bitmaps generated from the font files,
  OFL licence included), smooth dial arcs (a pixel table of the ring with coverage and
  soft ends), and the screen push moved to core 0 so drawing and sending overlap.
  **Owner on the device: "looks great, nice and smooth with the swipe and clean all the
  way around."** Test 4 is the current firmware.

- **29 Nov 2026: first pre-release v0.1.0-pre.1** (branch `release/v0.1.0-pre`, tag
  `v0.1.0-pre.1`). **Published by the owner on 29 Nov 2026:**
  https://github.com/Ceasar1010/ruckushub-speedometer-device/releases/tag/v0.1.0-pre.1
  (tag on commit 1bd0579; Claude's cloud sessions can't push tags or create releases).
  Firmware `firmware/speedometer/` (= test 5 + version on the start-up screen). Build
  guide PDF in `docs/`. From now on: work on `develop` (see RELEASES.md). Amazon links
  for the parts (owner): battery https://link.amazon/B07fdY5bA, screen/ESP32
  https://link.amazon/B03H7hzI5, GPS https://link.amazon/B00SErirZ.

- **29 Nov 2026, battery:** 3-hour drive **on battery alone** (Dial layout, 10 Hz GPS,
  screen on throughout): the battery % dropped about **30 %**, so roughly **10 % an hour,
  about 10 hours per charge** with the 1000 mAh 803040. (The % is estimated from voltage,
  so treat it as approximate; a full run-down test would confirm it.)
- **Development (develop, 0.2.0-dev):** Speed Test layout (##.##, MAX from the middle of
  the last three 10 Hz readings, double-tap to reset), info screens on swipe-left (Trip,
  Performance with automatic 0-30/0-60, GPS & device). Trip resets at power-on or by
  holding the Trip page. Simulator updated to match.

## Wireless (OTA) updates — planned, not started (agreed 29 Nov 2026)

Owner approved this plan; build it later, in this order.

**How:** two firmware slots (A/B). New firmware downloads into the unused slot, is checked,
then the device restarts into it; if the new firmware fails to start it rolls back by itself
(ESP-IDF app rollback: mark the new app valid only after it has started fine). The first
OTA-capable firmware goes on by USB with **Tools → Partition Scheme** set to a two-slot
scheme (e.g. "16M Flash (3MB APP/9.9MB FATFS)"); check the firmware (fonts are large) fits a slot.

**Steps 1–2 BUILT (29 Nov 2026):** `.github/workflows/firmware.yml` +
`.github/scripts/build-*.sh` + `updater/index.html`, published to the `gh-pages` branch →
https://ceasar1010.github.io/ruckushub-speedometer-device/ (owner turns on Pages: Settings →
Pages → Deploy from a branch → gh-pages / root). First CI build passed: firmware is 834 KB,
26 % of the 3 MB slot; GFX Library for Arduino pinned at 1.7.0. **Owner turned on Pages and
updated the device from the page: works (29 Nov 2026).** The owner's partition scheme
(16M Flash 3MB APP/9.9MB FATFS) already has the two OTA slots.

1. **GitHub builds the `.bin` (GitHub Actions, arduino-cli, ESP32 core 3.3.12):** every push
   to `develop` replaces a rolling "Dev build" pre-release; every published release gets its
   `.bin` (plus SHA-256) attached automatically.
2. **USB update web page (chosen 29 Nov 2026, option B; not a Windows .exe):** a page on
   GitHub Pages using Espressif's ESP Web Tools (Web Serial, Chrome/Edge on Windows, Mac,
   Linux, ChromeOS; not Firefox/Safari). Plug in by USB-C, pick Stable / Beta / Dev, click
   Update, choose the port. Normal updates write only the app (settings in NVS kept); first
   install or a partition change is a full install (erases settings, page says so). If not
   found: hold BOOT while plugging in. Also the easy way to do the first OTA-capable install.
3. **Phone web page (fallback, no internet needed):** Update page in settings (stopped only)
   → device starts its own Wi-Fi hotspot, shows name/password → phone opens the page →
   upload a `.bin`, progress ring on screen. Same page stores home Wi-Fi for step 4.
4. **GitHub check with an Update channel setting:**
   - **Stable**: latest official release (`main`).
   - **Beta**: pre-releases (`release/*`).
   - **Dev**: the rolling `develop` build.
   Shows "New: x.y.z (build abc1234)"; hold to install. Going to an older version asks first.
   Dev builds show a "DEV" tag on start-up and the GPS & device page.

**Rules:** only when stopped; on USB or battery above ~40 %; file checked (size + SHA-256)
before switching; settings kept (warn if a build changes their format); Wi-Fi off except
during an update; checks only when the Update page is opened. The repository must stay
**public** (no GitHub password on the device).

**Later:** maybe updates through the Speedometer phone app over Bluetooth (no longer needed for rides).
Optional for development: ArduinoOTA (upload from Arduino IDE over Wi-Fi).

## Firmware plan (`firmware/`, not started)

Arduino (ESP32 core), board settings: ESP32S3 Dev Module, PSRAM OPI/QSPI per Waveshare,
16 MB flash. Libraries: GFX Library for Arduino (QSPI AMOLED driver per the wiki) or LVGL,
TinyGPSPlus, Preferences (NVS), SD, NimBLE (later). Port the simulator's drawing
(arcs, lines, text only) to a full-screen canvas in PSRAM to avoid flicker.

Order: display + touch → GPS at 10 Hz → gauge → settings → USB sense + deep sleep →
SD recording → Bluetooth sync with the phone app.
