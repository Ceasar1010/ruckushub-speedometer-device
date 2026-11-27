# RuckusHub Speedometer device: project notes

A GPS speedometer for motorcycles and scooters (Ruckus, Grom, minis), built on a
round AMOLED ESP32-S3 board. Part of the RuckusHub ecosystem: rides recorded on the
device end up on https://ruckushub.me through the Speedometer phone app.

Status (Nov 2026): parts ordered. Interface designed and approved. Case is a first
concept with placeholder board sizes. No firmware yet.

---

## Parts

| Part | What | Notes |
| --- | --- | --- |
| Board | **Waveshare ESP32-S3-Touch-AMOLED-1.43** | ESP32-S3R8 (WiFi, Bluetooth 5 LE), 16 MB flash, 8 MB PSRAM. 1.43" round AMOLED, 466 × 466, QSPI. Capacitive touch (I2C, with interrupt). QMI8658 6-axis IMU. PCF85063 RTC (SH1.0 RTC battery header). TF (microSD) slot. MX1.25 Li-ion battery header with charging. USB-C. RST and BOOT buttons. UART and I2C SH1.0 4-pin connectors (2 cables included). 2 × 14-pin 1.27 mm headers. |
| GPS | **Beitian BN-220** | u-blox M8 (M8030). About 22 × 20 × 6 mm. 3.3 V logic. Defaults to 1 Hz at 9600 baud. Chosen over the BN-880: same chip and speed; the BN-880's compass is useless on a bike (steel, magnets). |
| Battery | **3.7 V 1000 mAh 803040 1S LiPo with protection board**, "Micro JST 1.25" 2-pin plug | About 8 × 30 × 40 mm. The seller's photo shows a 103450 2000 mAh cell; order the 1000 mAh option. Plug in the photo: **left = – (black), right = + (red)**, open side facing you. Check against the + mark on the board before plugging in. |

Earlier option, not used: Waveshare ESP32-S3-Touch-LCD-1.28 (240 × 240 LCD). The
AMOLED board won: brighter in sun, bigger, a ready UART connector, SD card, more PSRAM.

---

## Measurements still needed (when the parts arrive)

- [ ] Waveshare wiki for the ESP32-S3-Touch-AMOLED-1.43: **pin list** (display QSPI,
      touch I2C + INT, UART connector, I2C connector, SD card, both 2 × 14 headers,
      and whether a 5 V / VBUS pin is on a header) and the **dimension drawing**.
- [ ] Board outline W × H, corner shape, thickness (glass to tallest part on the back).
- [ ] Visible screen diameter and its centre relative to the board edges.
- [ ] Positions of USB-C, RST, BOOT, SD slot, battery plug, UART plug, mounting holes.
- [ ] Battery and BN-220 real sizes (calipers).
- [ ] Photos: both sides of the board, the BN-220, the battery plug next to the board's battery header.
- [ ] Handlebar size (7/8" or 1") if a bar clamp is wanted instead of a RAM ball.

---

## How it works

### GPS
- BN-220 on the board's **UART SH1.0 connector**: GPS TX → board RX, GPS RX → board TX,
  3.3 V, GND. Solder and heat-shrink the joins (vibration). Go by the module's printed
  labels, not wire colours.
- At every boot the firmware sends u-blox commands: **10 Hz** updates, **115200 baud**,
  and only the NMEA sentences needed (RMC, GGA). The BN-220 most likely forgets
  settings when unpowered, so they are sent each time (~0.5 s).
- Speed is GPS Doppler speed: about ±0.1–0.3 mph with a clear sky. No signal in
  tunnels; first fix 30 s to a few minutes, then seconds.

### Display behaviour
- Arc gauge eases toward each GPS reading every frame (~30 fps).
- Big number updates 4 times a second (readable at a glance).
- Under 1 mph shows 0 (GPS drift when stopped).
- "Searching for satellites" with `--` until there is a fix; satellite count at the top.
- Trip max shown at the bottom and as a white tick on the arc. Resets at the start of each ride.

### Power and auto-off
- Runs from the bike's **ignition-switched** 12 V through a good **waterproof
  12 V → USB-C converter**; the battery charges while riding.
- USB sense: voltage divider from the board's 5 V / VBUS pin to a GPIO **between 0 and 21**
  (only those can wake the ESP32-S3 from deep sleep):

  ```
  5V/VBUS ── 100kΩ ──┬── GPIO (sense)
                     │
                   100kΩ
                     │
                    GND
  ```
- Key off: 3 s countdown (a shorter dip, like engine crank, is ignored), save the ride,
  GPS to backup/off, screen off, **deep sleep**. Key on: wake in about 1 s.
- Planned for Bluetooth sync: stay awake about 2 minutes after key off so the phone can
  pick up the ride, then sleep.
- Deep sleep still draws a little (no hardware power switch on this board), about 1 mA or
  less: weeks of standby on 1000 mAh. Measure it once built.

### Battery safety
- Protected cell only. Mount out of direct sun. Foam padding, room to swell.
- LiPo shouldn't be charged above about 45 °C and degrades above about 60 °C.
  Check for swelling now and then; replace if puffy.

---

## Interface (approved, keep this design)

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
- Power-off overlay: "Power off / Shutting down in 3 / Restore power to cancel".
- Boot screen: "GPS" in green, "Speedometer" under it.

### Settings screen
- Open: **press and hold the screen 2 s while stopped** (< 3 mph). A white ring fills.
  Moving: shows "Stop to open settings".
- **Swipe left/right** between pages; dots at the top.
- Pages: **Units** (tap: MPH / KM/H) · **Gauge top speed** (tap: 40, 60, 80, 100, 120, 160,
  Auto; Auto picks the next scale above the all-time max × 1.15, 60 if none yet) ·
  **Trip max** (hold the Reset button 1.5 s, red ring fills) · **Brightness** (tap: Auto, Low,
  Medium, High).
- Closes after 10 s untouched ("Closing in n" for the last 3 s), or when the bike moves.
- Settings saved in flash (NVS), kept through power-off.
- Gloves: BOOT button (GPIO0) as a backup (hold = open settings, press = next), reachable
  through a small hole with a rubber cap. Later: change settings from the phone app.

---

## Rides and RuckusHub

Chosen route (**option 3**, after the speedometer itself works):

1. The device records each ride to the **SD card**: time, speed, position, elevation,
   lean angle (QMI8658). About one point per second.
2. The **Speedometer phone app** (in the `Ceasar1010/ruckushub` repo, folder `speedometer/`)
   connects to the device over **Bluetooth LE** and copies new rides into its ride history.
3. The rider taps the existing **Send to RuckusHub**. RuckusHub itself doesn't change.

Facts from the RuckusHub repo (checked Nov 2026):
- RuckusHub stores **speed and elevation over time, never the route** (privacy choice).
- The app uploads with `POST /api/app/rides` (Bearer token from `/app-connect`).
  Limits: ride ≤ 4 h, ≤ 14,400 samples, speed ≤ 90 m/s, distance ≤ 500 km, up to a year old.
- The phone app's ride format (`speedometer/src/lib/ride.ts`): points of
  `{ t, lat, lng, mps, alt, lean }` plus a summary. The device should record the same
  fields so its rides look like phone rides.
- `/app-connect` only hands tokens to the phone app (`APP_REDIRECT`). Option 3 doesn't
  need that to change.

Work this will need later:
- Phone app 1.3.0: Bluetooth (react-native-ble-plx or similar; EAS build, not Expo Go),
  Android "Nearby devices" permission asked only when pairing, "Add speedometer" with a
  6-digit pairing code shown on the device.
- RuckusHub site: update `/speedometer/privacy` and `speedometer/PLAY_STORE.md` to mention
  Bluetooth (copy change, fix bump per the site's version rule).
- Device: BLE service to list and send rides; ~150 KB for a 4 h ride.

Other ideas discussed: also write a GPX copy for other sites; WiFi download page
(hold BOOT, phone browser) as a fallback.

---

## Case

First concept: `case/case.scad` (OpenSCAD, free). All sizes are numbers at the top.
Previews: `case/preview-front.png`, `case/preview-back.png`, `case/preview-exploded.png`.

- Tub (front window + walls) and a screw-on back lid. Inside, front to back: TPU gasket
  ring, board, foam, battery, foam.
- **GPS pod on top, antenna facing the sky**, only plastic above it. Never behind the
  battery or board (the battery foil and the board block GPS).
- 4 corner pillars: M2.5 heat-set inserts for the lid screws; their ends clamp the board
  against the front gasket.
- Lid gasket groove (1.5 mm TPU cord or printed TPU). Pressure vent hole (M5, Gore-style).
- **PG7 cable gland** in the bottom for the power cable (sealed, no open USB hole).
- **AMPS pattern (30 × 38 mm, M4, nut traps)** on the lid: fits RAM 1" ball bases, bar
  clamps and most mount bases. Magnet mounts are fine for the electronics but not alone
  on a bike: vibration. Use a mechanical mount; rubber dampers.
- Material: **ASA** (best in sun and heat), PETG second choice. **Not PLA** (softens
  around 55–60 °C on a dashboard / in the sun). TPU for the gasket.
- Inside: hot glue or silicone on the battery plug (it has no latch), foam around the
  battery, soldered and heat-shrunk GPS wires. Optional conformal coating.
- To do once measured: real board size, screen position, USB-C plug room (right-angle
  plug), RST/BOOT access holes, SD access, check the battery clears the pillars
  (the file prints a warning if not).
- Current placeholder outside size: about 53 × 60 × 28 mm.

---

## Firmware plan (`firmware/`, not started)

Arduino (ESP32 core), board settings: ESP32S3 Dev Module, PSRAM OPI/QSPI per Waveshare,
16 MB flash. Libraries: GFX Library for Arduino (QSPI AMOLED driver per the wiki) or LVGL,
TinyGPSPlus, Preferences (NVS), SD, NimBLE (later). Port the simulator's drawing
(arcs, lines, text only) to a full-screen canvas in PSRAM to avoid flicker.

Order: display + touch → GPS at 10 Hz → gauge → settings → USB sense + deep sleep →
SD recording → Bluetooth sync with the phone app.
