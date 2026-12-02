// RuckusHub GPS Speedometer - firmware
// Version: see FW_VERSION below. Build guide: docs/build-guide.pdf
//
// (History: this grew from the bench tests in firmware/01_.. 05_.)
// ---------------------------------------------------------------------------
// Test 3 (touch, settings, themes, power) with the look and speed improved:
//   - smooth (anti-aliased) Barlow Condensed text at the simulator's sizes
//   - smooth arcs: dial track and speed arc with soft edges and soft ends
//   - the picture is sent to the screen from the second core while the next one is drawn
// Test 5 adds: smooth ticks, dots and rings; a glow on the arc in the amber/red zones;
// Auto brightness from the GPS time of day; a start-up sweep of the dial; and a
// Layout setting: Dial or Digits (one huge number).
//
// 0.3 adds: ride recording to the board's own memory (rides.cpp) and Wi-Fi: home Wi-Fi
// set-up from a phone, linking to RuckusHub with a code, bike choice and automatic ride
// upload (net.cpp). Wi-Fi signal icon on the speedometer.
//
// Needs: ESP32 package 3.3.12 and the library "GFX Library for Arduino".
// (U8g2 is no longer used.) Board settings as in test 2.
// ---------------------------------------------------------------------------

#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include <Arduino_GFX_Library.h>
#include "esp_sleep.h"
#include "display_bsp.h"
#include "aa_fonts.h"
#include "rides.h"
#include "net.h"

#define FW_VERSION "1.2.0-dev"

#define SCREEN_ROTATION 1    // 1 = upright with USB-C at the bottom
#define TOUCH_DEBUG false    // true = print touch positions in the Serial Monitor

#define GPS_RX_PIN 44
#define GPS_TX_PIN 43
#define BAT_ADC_PIN 4
#define BOOT_PIN 0
#define TOUCH_SDA 47
#define TOUCH_SCL 48
#define TOUCH_ADDR 0x38

const int S = DISPLAY_W;  // 466
const int C = S / 2;

// =====================================================================
// Colours and themes (from simulator.html)
// =====================================================================
static inline uint16_t C565(uint32_t rgb) {
  return ((rgb >> 8) & 0xF800) | ((rgb >> 5) & 0x07E0) | ((rgb >> 3) & 0x001F);
}
static uint32_t mixRGB(uint32_t a, uint32_t b, float t) {
  int r = ((a >> 16) & 255) + (((b >> 16) & 255) - ((a >> 16) & 255)) * t;
  int g = ((a >> 8) & 255) + (((b >> 8) & 255) - ((a >> 8) & 255)) * t;
  int bl = (a & 255) + ((b & 255) - (a & 255)) * t;
  return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)bl;
}

struct Theme {
  const char *name;
  uint32_t bg0, bg1;                 // gradient: centre, rim
  int32_t track;                     // -1 = darkened rim colour (colour themes)
  uint32_t tickMaj, tickMin, label, sub, num, dim, ok, warn;
  uint32_t z0, z1, z2;               // arc colours: low, middle, high
  int32_t ring, unit;                // -1 = none / same as label
  bool light;
};

// Order matches the simulator. "Auto" is index THEME_AUTO (Black by day, Night after sunset).
const Theme THEMES[] = {
  {"Black",  0x000000, 0x000000, 0x1d1f22, 0xd8d8d8, 0x6b6e74, 0x9b9ea5, 0xc9cbd0, 0xffffff, 0x4a4d53, 0x2fe07a, 0xffb020, 0x2fe07a, 0xffb020, 0xff3b30, -1, -1, false},
  {"Red",    0x3a0207, 0xd0101f, -1, 0xffffff, 0xffc2c7, 0xffc2c7, 0xffffff, 0xffffff, 0xffc2c7, 0x2fe07a, 0xffb020, 0x2fe07a, 0xffb020, 0xff3b30, -1, -1, false},
  {"Orange", 0x3d1400, 0xf06a0f, -1, 0xffffff, 0xffd3b3, 0xffd3b3, 0xffffff, 0xffffff, 0xffd3b3, 0x2fe07a, 0xffb020, 0x2fe07a, 0xffb020, 0xff3b30, -1, -1, false},
  {"Gold",   0x2e2200, 0xc99a00, -1, 0xffffff, 0xffe9a8, 0xffe9a8, 0xffffff, 0xffffff, 0xffe9a8, 0x2fe07a, 0xffb020, 0x2fe07a, 0xffb020, 0xff3b30, -1, -1, false},
  {"Green",  0x032614, 0x0f9d48, -1, 0xffffff, 0xbff0d2, 0xbff0d2, 0xffffff, 0xffffff, 0xbff0d2, 0x2fe07a, 0xffb020, 0x2fe07a, 0xffb020, 0xff3b30, -1, -1, false},
  {"Blue",   0x03133d, 0x1760e6, -1, 0xffffff, 0xc4d6ff, 0xc4d6ff, 0xffffff, 0xffffff, 0xc4d6ff, 0x2fe07a, 0xffb020, 0x2fe07a, 0xffb020, 0xff3b30, -1, -1, false},
  {"Purple", 0x1f0838, 0x7a2fd0, -1, 0xffffff, 0xe0ccff, 0xe0ccff, 0xffffff, 0xffffff, 0xe0ccff, 0x2fe07a, 0xffb020, 0x2fe07a, 0xffb020, 0xff3b30, -1, -1, false},
  {"Teal",   0x02292a, 0x0e9f9b, -1, 0xffffff, 0xb5f2ee, 0xb5f2ee, 0xffffff, 0xffffff, 0xb5f2ee, 0x2fe07a, 0xffb020, 0x2fe07a, 0xffb020, 0xff3b30, -1, -1, false},
  {"Night",  0x000000, 0x000000, 0x1c0907, 0xa3372f, 0x4a1714, 0x8a2e27, 0xa3372f, 0xff4a3d, 0x4a1714, 0xc0392b, 0xe0533f, 0x7d241d, 0xb8352a, 0xff3b30, -1, -1, false},
};
const int THEME_COUNT = sizeof(THEMES) / sizeof(THEMES[0]);  // 11
const int THEME_AUTO = THEME_COUNT;                           // the 12th choice
const int THEME_NIGHT = 8;

// Resolved colours for the current theme
struct Cols {
  uint16_t track, tickMaj, tickMin, label, sub, num, dim, ok, warn, z0, z1, z2, ring, unit, panel;
  bool light, hasRing;
} col;

// =====================================================================
// Settings (kept in flash)
// =====================================================================
Preferences prefs;
bool useMph = true;
int scaleChoice = 3;           // index into SCALES, or SCALE_AUTO
const int SCALES[] = {40, 60, 80, 100, 120, 160};
const int SCALE_COUNT = 6, SCALE_AUTO = 6;
int brightness = 0;            // 0 auto, 1 low, 2 medium, 3 high
const char *BRIGHT_NAMES[] = {"AUTO", "LOW", "MEDIUM", "HIGH"};
const uint8_t BRIGHT_LEVEL[] = {220, 90, 170, 255};
int appliedLevel = -1;
volatile int pendingBrightness = -1;   // sent to the screen by the push task, between pictures
bool showAlt = true;
int layout = 0;                // Layout: 0 Dial, 1 Digits, 2 Speed Test
const int LAYOUTS = 3;
int nightChoice = 2;           // Auto theme turns to Night this many hours after sunset
const float NIGHT_AFTER_H[] = {0, 1, 2, 3};
const int NIGHT_COUNT = 4;
int autoOffChoice = 2;         // index into AUTO_OFF_MIN (0 = never)
const int AUTO_OFF_MIN[] = {0, 5, 7, 10, 15, 30};
const int AUTO_OFF_COUNT = 6;
int themeChoice = 0;           // 0..THEME_COUNT-1 or THEME_AUTO
float allTimeMaxMph = 0;

void loadSettings() {
  prefs.begin("speedo", true);
  useMph = prefs.getBool("mph", true);
  scaleChoice = prefs.getInt("scale", 3);
  brightness = prefs.getInt("bright", 0);
  showAlt = prefs.getBool("alt", true);
  layout = prefs.getInt("layout", prefs.getBool("digits", false) ? 1 : 0);
  if (layout < 0 || layout >= LAYOUTS) layout = 0;
  themeChoice = prefs.getInt("theme", 0);
  autoOffChoice = prefs.getInt("autooff", 2);
  nightChoice = prefs.getInt("night", 2);
  if (nightChoice < 0 || nightChoice >= NIGHT_COUNT) nightChoice = 2;
  if (autoOffChoice < 0 || autoOffChoice >= AUTO_OFF_COUNT) autoOffChoice = 2;
  allTimeMaxMph = prefs.getFloat("allmax", 0);
  prefs.end();
  if (scaleChoice < 0 || scaleChoice > SCALE_AUTO) scaleChoice = 3;
  if (brightness < 0 || brightness > 3) brightness = 0;
  if (themeChoice < 0 || themeChoice > THEME_AUTO) themeChoice = 0;
}
void saveSettings() {
  prefs.begin("speedo", false);
  prefs.putBool("mph", useMph);
  prefs.putInt("scale", scaleChoice);
  prefs.putInt("bright", brightness);
  prefs.putBool("alt", showAlt);
  prefs.putInt("layout", layout);
  prefs.putInt("theme", themeChoice);
  prefs.putInt("autooff", autoOffChoice);
  prefs.putInt("night", nightChoice);
  prefs.putFloat("allmax", allTimeMaxMph);
  prefs.end();
}

float unitK() { return useMph ? 1.0f : 1.609344f; }   // mph -> display unit
int gaugeMax() {
  if (scaleChoice != SCALE_AUTO) return SCALES[scaleChoice];
  if (allTimeMaxMph <= 0) return 60;
  float top = allTimeMaxMph * unitK() * 1.15f;
  for (int i = 0; i < SCALE_COUNT; i++) if (SCALES[i] >= top) return SCALES[i];
  return 160;
}

// =====================================================================
// GPS
// =====================================================================
HardwareSerial GPS(1);
long gpsBaud = 0;
bool haveFix = false;
int satellites = 0;
float gpsMph = 0, altitudeM = 0;
bool haveAltitude = false;
unsigned long lastFixMs = 0;
float utcHours = -1, longitude = 0;   // for Auto theme (night after sunset)
float latitude = NAN;                 // only for working out sunset; never saved

bool tryBaud(long baud) {
  GPS.end();
  GPS.begin(baud, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
  unsigned long start = millis();
  int sentences = 0;
  char prev = 0;
  while (millis() - start < 2500) {
    while (GPS.available()) {
      char c = GPS.read();
      if (prev == '$' && c == 'G') sentences++;
      prev = c;
    }
  }
  return sentences >= 2;
}

void ubxSend(uint8_t cls, uint8_t id, const uint8_t *payload, uint16_t len) {
  uint8_t head[6] = {0xB5, 0x62, cls, id, (uint8_t)(len & 0xFF), (uint8_t)(len >> 8)};
  uint8_t a = 0, b = 0;
  for (int k = 2; k < 6; k++) { a += head[k]; b += a; }
  for (int k = 0; k < len; k++) { a += payload[k]; b += a; }
  GPS.write(head, 6);
  if (len) GPS.write(payload, len);
  GPS.write(a);
  GPS.write(b);
  GPS.flush();
}

void gpsSetup10Hz() {
  const uint8_t p[] = {
    0x00, 0x01, 0x00, 0x00,          // version 0, RAM layer
    0xCA, 0x00, 0x91, 0x20, 0x00,    // GLL off
    0xC0, 0x00, 0x91, 0x20, 0x00,    // GSA off
    0xC5, 0x00, 0x91, 0x20, 0x00,    // GSV off
    0xB1, 0x00, 0x91, 0x20, 0x00,    // VTG off
    0x01, 0x00, 0x21, 0x30, 100, 0   // measure every 100 ms
  };
  ubxSend(0x06, 0x8A, p, sizeof(p));  // UBX-CFG-VALSET
}

void gpsBackupMode() {
  // UBX-RXM-PMREQ: sleep until data arrives on its RX line (keeps satellite data)
  const uint8_t p[] = {0x00, 0x00, 0x00, 0x00,   // version, reserved
                       0x00, 0x00, 0x00, 0x00,   // duration 0 = until woken
                       0x02, 0x00, 0x00, 0x00,   // flags: backup
                       0x08, 0x00, 0x00, 0x00};  // wake on UART RX
  ubxSend(0x02, 0x41, p, sizeof(p));
}

int splitFields(const String &line, String fields[], int maxFields) {
  int count = 0, start = 0;
  for (int i = 0; i <= (int)line.length() && count < maxFields; i++) {
    if (i == (int)line.length() || line[i] == ',' || line[i] == '*') {
      fields[count++] = line.substring(start, i);
      start = i + 1;
    }
  }
  return count;
}

float recentMph[5] = {0, 0, 0, 0, 0};
int recentIdx = 0;

// Speed held for the last half second (the lowest of the last 5 readings).
// GPS jitter while standing still can't fake this.
float heldMph() {
  float h = recentMph[0];
  for (int i = 1; i < 5; i++) h = min(h, recentMph[i]);
  return h;
}

// Really riding: held above 5 mph for 2 seconds (updated each frame in loop()).
bool riding = false;
unsigned long ridingSince = 0;

// ---- Extra GPS data for the info screens and Speed Test ----
float courseDeg = -1;          // direction of travel, -1 = unknown
int fixQuality = 0;            // GGA: 0 none, 1 GPS, 2 SBAS/DGPS
float hdop = 0;                // GGA horizontal dilution (lower = better geometry)
char utcText[12] = "--:--:--";
char utcHms[7] = "";           // hhmmss from the GPS
char utcDate[12] = "";         // "2026-11-30" from the GPS
unsigned long rmcCount = 0;    // for the update rate
float gpsRateHz = 0;

float testMaxMph = 0;          // Speed Test MAX (a single-reading spike can't set it)
float lastThree[3] = {0, 0, 0};
int lastThreeIdx = 0;

// Trip (since power-on or the last reset)
double tripMiles = 0;
float movingSecs = 0;
float climbM = 0, climbRefM = NAN;
unsigned long lastRmcMs = 0;

// 0-30 / 0-60 (mph) or 0-50 / 0-100 (km/h), measured from a stop
float accLast1 = 0, accLast2 = 0, accBest1 = 0, accBest2 = 0;   // seconds, 0 = none
bool accMph = true;            // unit the results were measured in
bool accArmed = false;
unsigned long accStoppedSince = 0, accLaunchMs = 0, accPrevMs = 0;
float accPrevMph = 0;
bool accGot1 = false;

void resetAccel() { accLast1 = accLast2 = accBest1 = accBest2 = 0; accArmed = false; accLaunchMs = 0; }

void accelUpdate(float mph, unsigned long now) {
  if (accMph != useMph) { resetAccel(); accMph = useMph; }
  const float T1 = useMph ? 30.0f : 50.0f / 1.609344f;
  const float T2 = useMph ? 60.0f : 100.0f / 1.609344f;
  if (mph < 1.0f) {
    if (!accStoppedSince) accStoppedSince = now;
    if (now - accStoppedSince >= 1000) { accArmed = true; accLaunchMs = 0; accGot1 = false; }
  } else {
    accStoppedSince = 0;
  }
  if (accArmed && !accLaunchMs && mph >= 1.0f && accPrevMs) {
    float f = (1.0f - accPrevMph) / max(0.01f, mph - accPrevMph);       // when it crossed 1 mph
    accLaunchMs = accPrevMs + (unsigned long)(constrain(f, 0.0f, 1.0f) * (now - accPrevMs));
  }
  if (accArmed && accLaunchMs) {
    auto crossed = [&](float T) -> float {                              // seconds since launch, or -1
      if (accPrevMph < T && mph >= T) {
        float f = (T - accPrevMph) / max(0.01f, mph - accPrevMph);
        return ((accPrevMs + f * (now - accPrevMs)) - accLaunchMs) / 1000.0f;
      }
      return -1;
    };
    float t1 = crossed(T1);
    if (t1 > 0 && !accGot1) { accGot1 = true; accLast1 = t1; if (!accBest1 || t1 < accBest1) accBest1 = t1; }
    float t2 = crossed(T2);
    if (t2 > 0) { accLast2 = t2; if (!accBest2 || t2 < accBest2) accBest2 = t2; accArmed = false; }
    if (now - accLaunchMs > 60000) accArmed = false;                    // gave up
  }
  accPrevMph = mph;
  accPrevMs = now;
}

void resetTrip() { tripMiles = 0; movingSecs = 0; climbM = 0; climbRefM = NAN; }

void handleSentence(const String &line) {
  if (!line.startsWith("$G") || line.length() < 7) return;
  String f[20];
  int n = splitFields(line, f, 20);
  String type = line.substring(3, 6);
  if (type == "RMC" && n > 9) {
    haveFix = (f[2] == "A");
    rmcCount++;
    if (f[1].length() >= 6) {
      utcHours = f[1].substring(0, 2).toInt() + f[1].substring(2, 4).toInt() / 60.0f;
      snprintf(utcText, sizeof(utcText), "%s:%s:%s", f[1].substring(0, 2).c_str(), f[1].substring(2, 4).c_str(), f[1].substring(4, 6).c_str());
      strlcpy(utcHms, f[1].substring(0, 6).c_str(), sizeof(utcHms));
    }
    if (f[9].length() == 6 && f[9] != "000000") {   // date ddmmyy
      snprintf(utcDate, sizeof(utcDate), "20%s-%s-%s", f[9].substring(4, 6).c_str(), f[9].substring(2, 4).c_str(), f[9].substring(0, 2).c_str());
    }
    if (haveFix) {
      lastFixMs = millis();
      float mph = f[7].toFloat() * 1.15078f;
      gpsMph = mph < 1.0f ? 0 : mph;
      unsigned long now = millis();
      // Speed Test MAX: the middle of the last three readings, so one spike can't set it
      lastThree[lastThreeIdx] = gpsMph;
      lastThreeIdx = (lastThreeIdx + 1) % 3;
      float a = lastThree[0], b = lastThree[1], c3 = lastThree[2];
      float mid = max(min(a, b), min(max(a, b), c3));
      if (mid > testMaxMph) testMaxMph = mid;
      // Trip: distance and moving time (only while really moving)
      if (lastRmcMs) {
        float dt = min(0.5f, (now - lastRmcMs) / 1000.0f);
        if (gpsMph >= 1.0f) { tripMiles += gpsMph * dt / 3600.0; movingSecs += dt; }
      }
      lastRmcMs = now;
      courseDeg = (gpsMph >= 3.0f && f[8].length() > 0) ? f[8].toFloat() : -1;
      accelUpdate(gpsMph, now);
      if (f[5].length() > 3) {
        float raw = f[5].toFloat();                 // dddmm.mmmm
        int deg = (int)(raw / 100);
        longitude = deg + (raw - deg * 100) / 60.0f;
        if (f[6] == "W") longitude = -longitude;
      }
      if (f[3].length() > 3) {
        float raw = f[3].toFloat();                 // ddmm.mmmm
        int deg = (int)(raw / 100);
        latitude = deg + (raw - deg * 100) / 60.0f;
        if (f[4] == "S") latitude = -latitude;
      }
    } else {
      gpsMph = 0;
    }
    recentMph[recentIdx] = gpsMph;
    recentIdx = (recentIdx + 1) % 5;
  } else if (type == "GGA" && n > 9) {
    satellites = f[7].toInt();
    fixQuality = f[6].toInt();
    hdop = f[8].toFloat();
    if (f[9].length() > 0) {
      altitudeM = f[9].toFloat();
      haveAltitude = true;
    }
  }
}

void readGPS() {
  static String line;
  while (GPS.available()) {
    char c = GPS.read();
    if (c == '\n') {
      handleSentence(line);
      line = "";
    } else if (c != '\r' && line.length() < 120) {
      line += c;
    }
  }
  if (haveFix && millis() - lastFixMs > 3000) haveFix = false;
}

float solarHour() {   // rough local sun time from GPS time and longitude, or -1
  if (utcHours < 0) return -1;
  return fmodf(utcHours + longitude / 15.0f + 48.0f, 24.0f);
}

// Sunrise or sunset in UTC hours for a date and place (standard almanac formula, accurate
// to a couple of minutes). Returns -1 if the sun doesn't rise that day, -2 if it doesn't set.
float sunEventUtc(int year, int month, int day, float lat, float lon, bool rise) {
  const float D = PI / 180.0f;
  int n1 = 275 * month / 9, n2 = (month + 9) / 12, n3 = 1 + (year - 4 * (year / 4) + 2) / 3;
  int N = n1 - n2 * n3 + day - 30;                        // day of the year
  float lngHour = lon / 15.0f;
  float t = N + ((rise ? 6.0f : 18.0f) - lngHour) / 24.0f;
  float M = 0.9856f * t - 3.289f;
  float L = fmodf(M + 1.916f * sinf(M * D) + 0.020f * sinf(2 * M * D) + 282.634f + 720.0f, 360.0f);
  float RA = fmodf(atanf(0.91764f * tanf(L * D)) / D + 720.0f, 360.0f);
  RA += floorf(L / 90.0f) * 90.0f - floorf(RA / 90.0f) * 90.0f;
  RA /= 15.0f;
  float sinDec = 0.39782f * sinf(L * D), cosDec = cosf(asinf(sinDec));
  float cosH = (cosf(90.833f * D) - sinDec * sinf(lat * D)) / (cosDec * cosf(lat * D));
  if (cosH > 1) return -1;
  if (cosH < -1) return -2;
  float H = (rise ? 360.0f - acosf(cosH) / D : acosf(cosH) / D) / 15.0f;
  float T = H + RA - 0.06571f * t - 6.622f;
  return fmodf(T - lngHour + 48.0f, 24.0f);
}

// Night (for the Auto theme): from the chosen time after sunset until sunrise. Without a
// GPS position or date yet, a rough guess from the time and longitude.
bool isNightNow() {
  if (utcHours < 0) return false;
  int y, mo, d;
  if (isnan(latitude) || !utcDate[0] || sscanf(utcDate, "%d-%d-%d", &y, &mo, &d) != 3) {
    float solar = fmodf(utcHours + longitude / 15.0f + 48.0f, 24.0f);  // rough local sun time
    return solar < 6.5f || solar > 18.5f + NIGHT_AFTER_H[nightChoice];
  }
  static float setH = 0, riseH = 0;
  static unsigned long calcMs = 0;
  if (!calcMs || millis() - calcMs > 60000) {           // once a minute is plenty
    calcMs = millis();
    setH = sunEventUtc(y, mo, d, latitude, longitude, false);
    riseH = sunEventUtc(y, mo, d, latitude, longitude, true);
  }
  if (setH == -1 || riseH == -1) return true;           // polar night
  if (setH == -2 || riseH == -2) return false;          // midnight sun
  float sinceSet = fmodf(utcHours - setH + 48.0f, 24.0f);
  float nightLen = fmodf(riseH - setH + 48.0f, 24.0f);
  return sinceSet >= NIGHT_AFTER_H[nightChoice] && sinceSet < nightLen;
}

// Auto brightness: full in daylight, medium at dawn/dusk, low at night (GPS time).
uint8_t autoLevel() {
  float h = solarHour();
  if (h < 0) return 220;
  if (h >= 7.5f && h < 17.5f) return 255;
  if ((h >= 6.0f && h < 7.5f) || (h >= 17.5f && h < 19.0f)) return 170;
  return 90;
}
const char *autoBrightName() {
  uint8_t l = autoLevel();
  return l >= 255 ? "Day" : l >= 220 ? "No GPS time yet" : l >= 170 ? "Dusk" : "Night";
}
void applyBrightness() {
  int level = brightness == 0 ? autoLevel() : BRIGHT_LEVEL[brightness];
  if (level != appliedLevel) { appliedLevel = level; pendingBrightness = level; }
}

// =====================================================================
// Battery and power
// =====================================================================
// If a multimeter on the BAT pin reads differently from the voltage on the Power page,
// set this to (multimeter volts / shown volts), e.g. 1.012.
#define BAT_CAL 1.000f

float readBattery() {
  uint32_t sum = 0;
  for (int i = 0; i < 16; i++) sum += analogReadMilliVolts(BAT_ADC_PIN);
  return sum / 16.0f * 3.0f / 1000.0f * BAT_CAL;
}

// Typical single-cell LiPo resting voltage -> charge left.
int ocvPercent(float v) {
  static const float V[] = {3.30, 3.50, 3.60, 3.68, 3.71, 3.73, 3.75, 3.77, 3.79, 3.80, 3.82,
                            3.84, 3.85, 3.87, 3.91, 3.95, 3.98, 4.02, 4.08, 4.11, 4.15, 4.20};
  static const float P[] = {0, 3, 6, 10, 15, 20, 25, 30, 35, 40, 45,
                            50, 55, 60, 65, 70, 75, 80, 85, 90, 95, 100};
  const int N = sizeof(V) / sizeof(V[0]);
  if (v <= V[0]) return 0;
  for (int i = 1; i < N; i++)
    if (v <= V[i]) return (int)(P[i - 1] + (P[i] - P[i - 1]) * (v - V[i - 1]) / (V[i] - V[i - 1]));
  return 100;
}

// ---- Battery state shown on screen ----
// The board can't tell us when it's charging, so it's worked out from the voltage:
// plugging in makes it jump up, unplugging makes it drop, and a slow steady rise also
// means charging. While charging the voltage reads about 0.1 V high, so that is taken
// off, and 100 % is only shown after it has sat at full voltage for 20 minutes.
bool charging = false;
bool bootCharging = false;          // woke up because USB was plugged in
float batteryPctF = -1;             // smoothed percentage
int batteryPct = 50;
unsigned long fullSince = 0;
float minuteV[6] = {0, 0, 0, 0, 0, 0};
int minuteIdx = 0, minuteCount = 0;

void updateBattery(float v, float prevV, unsigned long now) {
  static unsigned long lastMinute = 0;
  if (prevV > 0) {
    float step = v - prevV;
    if (step > 0.05f) charging = true;           // just plugged in
    if (step < -0.05f) { charging = false; fullSince = 0; }   // just unplugged
  }
  if (now - lastMinute >= 60000 || lastMinute == 0) {         // slow trend over 5 minutes
    lastMinute = now;
    minuteV[minuteIdx] = v;
    minuteIdx = (minuteIdx + 1) % 6;
    if (minuteCount < 6) minuteCount++;
    if (minuteCount == 6) {
      float oldest = minuteV[minuteIdx];
      if (!charging && v - oldest > 0.03f) charging = true;
      if (charging && v - oldest < -0.03f) { charging = false; fullSince = 0; }
    }
  }
  int target;
  if (charging) {
    if (v >= 4.17f) { if (!fullSince) fullSince = now; } else fullSince = 0;
    bool full = fullSince && now - fullSince > 20UL * 60UL * 1000UL;
    target = full ? 100 : min(99, ocvPercent(v - 0.10f));
  } else {
    target = ocvPercent(v + 0.03f);              // small allowance for the load while running
  }
  if (batteryPctF < 0) batteryPctF = target;
  else batteryPctF += (target - batteryPctF) * 0.15f;   // no jumping around
  batteryPct = (int)roundf(batteryPctF);
}

// Kept through deep sleep: battery voltage while off, to notice USB being plugged in
RTC_DATA_ATTR float offBatteryV = 0;
const uint64_t OFF_CHECK_US = 10ULL * 1000000ULL;  // check every 10 s while off

void goToSleep() {
  offBatteryV = 0;                                  // measured at the first check
  esp_sleep_enable_ext0_wakeup((gpio_num_t)BOOT_PIN, 0);  // BOOT pressed
  esp_sleep_enable_timer_wakeup(OFF_CHECK_US);
  esp_deep_sleep_start();
}

// Called first thing in setup(). Returns only if we should turn on.
void checkWakeReason() {
  esp_sleep_wakeup_cause_t why = esp_sleep_get_wakeup_cause();
  if (why != ESP_SLEEP_WAKEUP_TIMER) return;        // power-on, RST or BOOT: turn on
  float v = readBattery();
  if (offBatteryV == 0) {
    offBatteryV = v;                                // first check: remember the resting voltage
  } else if (v > offBatteryV + 0.06f) {
    bootCharging = true;
    return;                                         // voltage jumped: USB was plugged in
  } else if (v < offBatteryV) {
    offBatteryV = v;                                // follow slow discharge
  }
  esp_sleep_enable_ext0_wakeup((gpio_num_t)BOOT_PIN, 0);
  esp_sleep_enable_timer_wakeup(OFF_CHECK_US);
  esp_deep_sleep_start();
}

// =====================================================================
// Screen, buffers and drawing helpers
// =====================================================================
Arduino_Canvas *gfx = nullptr;
uint16_t *bgGauge = nullptr;   // theme background + dial (track, ticks, numbers)
uint16_t *bgPlain = nullptr;   // theme background only (settings screen)
const size_t FRAME_BYTES = (size_t)S * S * 2;

const float ARC_START = 135, SWEEP = 270;
const int ARC_OUT = 226, ARC_IN = 200;

void arc(int rOut, int rIn, float a, float b, uint16_t c) {
  if (b - a < 0.3f) return;
  if (b > 360.0f) {
    if (a < 360.0f) gfx->fillArc(C, C, rOut, rIn, a, 360.0f, c);
    float a2 = max(0.0f, a - 360.0f), b2 = b - 360.0f;
    if (b2 - a2 >= 0.3f) gfx->fillArc(C, C, rOut, rIn, a2, b2, c);
    return;
  }
  gfx->fillArc(C, C, rOut, rIn, a, b, c);
}

void thickLine(float x0, float y0, float x1, float y1, float w, uint16_t c) {
  float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
  if (len < 0.01f) return;
  float nx = -dy / len * w / 2, ny = dx / len * w / 2;
  gfx->fillTriangle(x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, c);
  gfx->fillTriangle(x0 + nx, y0 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny, c);
}

// ---------- Smooth text and arcs, drawn straight into the picture buffer ----------
// Where pixel (x, y) of the rotated picture sits in the buffer: found at start-up by
// drawing test pixels, so it's right for any SCREEN_ROTATION.
int32_t pmBase = 0, pmStepX = 1, pmStepY = S;

void calibratePixelMap() {
  uint16_t *fb = gfx->getFramebuffer();
  int32_t idx[3];
  const int px[3] = {0, 1, 0}, py[3] = {0, 0, 1};
  for (int k = 0; k < 3; k++) {
    gfx->fillScreen(0);
    gfx->drawPixel(px[k], py[k], 0xFFFF);
    idx[k] = 0;
    for (int32_t i = 0; i < S * S; i++) if (fb[i]) { idx[k] = i; break; }
  }
  pmBase = idx[0];
  pmStepX = idx[1] - idx[0];
  pmStepY = idx[2] - idx[0];
  gfx->fillScreen(0);
}

static inline uint16_t blend565(uint16_t bg, uint16_t fg, uint32_t a /*0..255*/) {
  int br = bg >> 11, bgn = (bg >> 5) & 63, bb = bg & 31;
  int fr = fg >> 11, fgn = (fg >> 5) & 63, fb = fg & 31;
  int ia = (int)a;
  br += ((fr - br) * ia + 127) / 255;
  bgn += ((fgn - bgn) * ia + 127) / 255;
  bb += ((fb - bb) * ia + 127) / 255;
  return (uint16_t)((br << 11) | (bgn << 5) | bb);
}

static inline void blendPixel(int x, int y, uint16_t c, uint32_t a) {
  if ((unsigned)x >= (unsigned)S || (unsigned)y >= (unsigned)S || a == 0) return;
  uint16_t *p = gfx->getFramebuffer() + pmBase + x * pmStepX + y * pmStepY;
  *p = a >= 255 ? c : blend565(*p, c, a);
}

int textWidth(const char *s, const AAFont &f) {
  int w = 0;
  for (; *s; s++) {
    uint8_t ch = *s;
    if (ch >= f.first && ch <= f.last) w += f.glyphs[ch - f.first].adv;
  }
  return w;
}

// Text with its left end at x, baseline at y.
void leftText(const char *s, int x, int y, const AAFont &f, uint16_t c) {
  for (; *s; s++) {
    uint8_t ch = *s;
    if (ch < f.first || ch > f.last) continue;
    const AAGlyph &g = f.glyphs[ch - f.first];
    const uint8_t *bmp = f.bmp + g.offset;
    int rowBytes = (g.w + 1) / 2;
    for (int r = 0; r < g.h; r++) {
      const uint8_t *row = bmp + r * rowBytes;
      int yy = y + g.yo + r;
      for (int col = 0; col < g.w; col++) {
        uint8_t v = (col & 1) ? (row[col >> 1] & 0x0F) : (row[col >> 1] >> 4);
        if (v) blendPixel(x + g.xo + col, yy, c, v * 17);
      }
    }
    x += g.adv;
  }
}

// Text with its middle at x, baseline at y.
void centerText(const char *s, int x, int y, const AAFont &f, uint16_t c) {
  leftText(s, x - textWidth(s, f) / 2, y, f, c);
}

// Smooth dial arc: the pixels of the ring, worked out once (position along the dial in
// degrees and how much of each pixel the ring covers), then filled up to any angle.
struct ArcPx { int16_t x, y; int16_t pos64; uint8_t cov; };
ArcPx *arcPx = nullptr;
int arcCount = 0;

void buildArcTable() {
  const float rOut = ARC_OUT + 0.5f, rIn = ARC_IN - 0.5f;
  int cap = 40000;
  arcPx = (ArcPx *)ps_malloc(sizeof(ArcPx) * cap);
  arcCount = 0;
  for (int y = C - ARC_OUT - 2; y <= C + ARC_OUT + 2; y++) {
    for (int x = C - ARC_OUT - 2; x <= C + ARC_OUT + 2; x++) {
      float dx = x - C, dy = y - C, r = sqrtf(dx * dx + dy * dy);
      float cov = min(1.0f, max(0.0f, rOut - r)) * min(1.0f, max(0.0f, r - rIn));
      if (cov <= 0) continue;
      float pos = degrees(atan2f(dy, dx)) - ARC_START;     // 0 at the dial's start
      while (pos < -2) pos += 360;
      while (pos >= 358) pos -= 360;
      if (pos > SWEEP + 2) continue;
      if (arcCount < cap) arcPx[arcCount++] = {(int16_t)x, (int16_t)y, (int16_t)(pos * 64), (uint8_t)(cov * 255)};
    }
  }
}

// Fill the dial ring from its start to `endDeg` (0..270) with soft edges and soft ends.
void aaArc(float endDeg, uint16_t c) {
  if (!arcPx || endDeg <= 0) return;
  const float pxPerDeg = (ARC_IN + ARC_OUT) * 0.5f * 3.14159265f / 180.0f;
  for (int i = 0; i < arcCount; i++) {
    const ArcPx &p = arcPx[i];
    float pos = p.pos64 / 64.0f;
    float endA = (endDeg - pos) * pxPerDeg + 0.5f;
    if (endA <= 0) continue;
    float startA = pos * pxPerDeg + 0.5f;
    if (startA <= 0) continue;
    float a = min(1.0f, min(endA, startA)) * p.cov;
    blendPixel(p.x, p.y, c, (uint32_t)a);
  }
}

// Soft glow just outside and inside the ring, lit up to `endDeg`.
struct GlowPx { int16_t x, y; int16_t pos64; uint8_t fall; };
GlowPx *glowPx = nullptr;
int glowCount = 0;
const float GLOW_W = 12.0f;

void buildGlowTable() {
  int cap = 50000;
  glowPx = (GlowPx *)ps_malloc(sizeof(GlowPx) * cap);
  glowCount = 0;
  if (!glowPx) return;
  for (int y = C - ARC_OUT - 14; y <= C + ARC_OUT + 14; y++) {
    for (int x = C - ARC_OUT - 14; x <= C + ARC_OUT + 14; x++) {
      float dx = x - C, dy = y - C, r = sqrtf(dx * dx + dy * dy);
      float d = r > ARC_OUT ? r - ARC_OUT : (r < ARC_IN ? ARC_IN - r : -1);
      if (d < 0 || d > GLOW_W) continue;
      float f = 1.0f - d / GLOW_W;
      float pos = degrees(atan2f(dy, dx)) - ARC_START;
      while (pos < -6) pos += 360;
      while (pos >= 354) pos -= 360;
      if (pos > SWEEP + 6) continue;
      if (glowCount < cap) glowPx[glowCount++] = {(int16_t)x, (int16_t)y, (int16_t)(pos * 64), (uint8_t)(f * f * 255)};
    }
  }
}

void aaGlow(float endDeg, uint16_t c, float strength) {
  if (!glowPx || endDeg <= 0 || strength <= 0) return;
  const float pxPerDeg = (ARC_IN + ARC_OUT) * 0.5f * 3.14159265f / 180.0f;
  for (int i = 0; i < glowCount; i++) {
    const GlowPx &p = glowPx[i];
    float pos = p.pos64 / 64.0f;
    float e = (endDeg - pos) * pxPerDeg / 8.0f + 0.5f;   // glow fades out past the tip
    if (e <= 0) continue;
    float st = pos * pxPerDeg / 8.0f + 0.5f;
    if (st <= 0) continue;
    float a = min(1.0f, min(e, st)) * p.fall * strength;
    blendPixel(p.x, p.y, c, (uint32_t)a);
  }
}

// Filled circle with a soft edge.
void aaDisc(float cx, float cy, float r, uint16_t c) {
  int x0 = (int)floorf(cx - r - 1), x1 = (int)ceilf(cx + r + 1);
  int y0 = (int)floorf(cy - r - 1), y1 = (int)ceilf(cy + r + 1);
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++) {
      float d = sqrtf((x - cx) * (x - cx) + (y - cy) * (y - cy));
      float a = r + 0.5f - d;
      if (a > 0) blendPixel(x, y, c, (uint32_t)(min(1.0f, a) * 255));
    }
}

// Line of width w with soft edges and rounded ends.
void aaLine(float x0, float y0, float x1, float y1, float w, uint16_t c) {
  float dx = x1 - x0, dy = y1 - y0, len2 = dx * dx + dy * dy;
  float h = w / 2 + 1;
  int bx0 = (int)floorf(min(x0, x1) - h), bx1 = (int)ceilf(max(x0, x1) + h);
  int by0 = (int)floorf(min(y0, y1) - h), by1 = (int)ceilf(max(y0, y1) + h);
  for (int y = by0; y <= by1; y++)
    for (int x = bx0; x <= bx1; x++) {
      float t = len2 > 0 ? ((x - x0) * dx + (y - y0) * dy) / len2 : 0;
      t = constrain(t, 0.0f, 1.0f);
      float ex = x0 + t * dx - x, ey = y0 + t * dy - y;
      float a = w / 2 + 0.5f - sqrtf(ex * ex + ey * ey);
      if (a > 0) blendPixel(x, y, c, (uint32_t)(min(1.0f, a) * 255));
    }
}

// Ring (or part of one) of radius r and width w, from startDeg (screen angle, -90 = top)
// clockwise for sweepDeg, with soft edges.
void aaRingArc(float cx, float cy, float r, float w, float startDeg, float sweepDeg, uint16_t c) {
  if (sweepDeg <= 0) return;
  const float ppd = r * 3.14159265f / 180.0f;
  int R = (int)ceilf(r + w / 2 + 1);
  for (int y = (int)cy - R; y <= (int)cy + R; y++)
    for (int x = (int)cx - R; x <= (int)cx + R; x++) {
      float dx = x - cx, dy = y - cy, d = sqrtf(dx * dx + dy * dy);
      float cov = w / 2 + 0.5f - fabsf(d - r);
      if (cov <= 0) continue;
      cov = min(1.0f, cov);
      if (sweepDeg < 360) {
        float ang = degrees(atan2f(dy, dx)) - startDeg;
        while (ang < 0) ang += 360;
        while (ang >= 360) ang -= 360;
        if (ang > 359) ang -= 360;
        float e = (sweepDeg - ang) * ppd + 0.5f, st = ang * ppd + 0.5f;
        if (e <= 0 || st <= 0) continue;
        cov *= min(1.0f, min(e, st));
      }
      blendPixel(x, y, c, (uint32_t)(cov * 255));
    }
}

int activeTheme() {
  if (themeChoice == THEME_AUTO) return isNightNow() ? THEME_NIGHT : 0;
  return themeChoice;
}

void resolveColours(int t) {
  const Theme &T = THEMES[t];
  uint32_t rimMix = mixRGB(T.bg0, T.bg1, 0.91f);
  uint32_t track;
  if (T.track == -1) track = mixRGB(rimMix, 0x000000, 0.55f);       // dark band on colour
  else if (T.track == -2) track = mixRGB(rimMix, 0x000000, 0.14f);  // light themes
  else track = T.track;
  col.track = C565(track);
  col.tickMaj = C565(T.tickMaj); col.tickMin = C565(T.tickMin);
  col.label = C565(T.label); col.sub = C565(T.sub); col.num = C565(T.num);
  col.dim = C565(T.dim); col.ok = C565(T.ok); col.warn = C565(T.warn);
  col.z0 = C565(T.z0); col.z1 = C565(T.z1); col.z2 = C565(T.z2);
  col.hasRing = T.ring >= 0;
  col.ring = col.hasRing ? C565(T.ring) : 0;
  col.unit = T.unit >= 0 ? C565(T.unit) : col.label;
  col.light = T.light;
  col.panel = T.light ? C565(0xffffff) : C565(0x141518);
}

// Builds the two background buffers. Called when theme, units or gauge scale change.
int builtTheme = -1, builtMax = -1;
bool builtMph = true;
void buildBackgrounds() {
  int t = activeTheme();
  resolveColours(t);
  const Theme &T = THEMES[t];
  uint16_t *fb = gfx->getFramebuffer();

  // Radial gradient, centre slightly above the middle (as in the simulator)
  gfx->fillScreen(0);
  const float cy = C * 0.92f, R = S / 2.0f;
  for (int y = 0; y < S; y++) {
    for (int x = 0; x < S; x++) {
      float dx = x - C, dy = y - C;
      if (dx * dx + dy * dy > R * R) continue;
      float gy = y - cy;
      float tt = sqrtf(dx * dx + gy * gy) / R;
      if (tt > 1) tt = 1;
      gfx->drawPixel(x, y, C565(mixRGB(T.bg0, T.bg1, tt)));
    }
  }
  if (col.hasRing) {
    for (int r = S / 2 - 5; r <= S / 2 - 1; r++) gfx->drawCircle(C, C, r, col.ring);
  }
  memcpy(bgPlain, fb, FRAME_BYTES);

  // Dial: track, ticks and numbers
  int maxv = gaugeMax();
  aaArc(SWEEP, col.track);
  int step = 10, lab = maxv <= 60 ? 10 : maxv <= 100 ? 20 : 40;
  if (maxv > 100) step = 20;
  char buf[8];
  for (int s = 0; s <= maxv; s += step) {
    float a = radians(ARC_START + SWEEP * s / (float)maxv);
    bool big = (s % lab == 0);
    float rA = ARC_IN - 8, rB = ARC_IN - (big ? 24 : 16);
    aaLine(C + cosf(a) * rA, C + sinf(a) * rA, C + cosf(a) * rB, C + sinf(a) * rB, big ? 3.2f : 2.2f, big ? col.tickMaj : col.tickMin);
    if (big) {
      snprintf(buf, sizeof(buf), "%d", s);
      centerText(buf, C + cosf(a) * (ARC_IN - 46), C + sinf(a) * (ARC_IN - 46) + 9, AA_24, col.label);
    }
  }
  memcpy(bgGauge, fb, FRAME_BYTES);

  builtTheme = t;
  builtMax = maxv;
  builtMph = useMph;
}

void backgroundsUpToDate() {
  if (activeTheme() != builtTheme || gaugeMax() != builtMax || useMph != builtMph) buildBackgrounds();
}

// =====================================================================
// Touch (FT3168 on I2C)
// =====================================================================
// Touch statistics for the Serial Monitor (reset every 5 s)
unsigned long touchReads = 0, touchFinger = 0, touchErrors = 0;

// Reads one register block the same way Waveshare's driver does (address, then data).
bool touchReadRegs(uint8_t reg, uint8_t *buf, uint8_t len) {
  Wire.beginTransmission(TOUCH_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(true) != 0) return false;
  if (Wire.requestFrom((uint8_t)TOUCH_ADDR, len) != len) return false;
  for (int i = 0; i < len; i++) buf[i] = Wire.read();
  return true;
}

bool readTouch(int &x, int &y) {
  touchReads++;
  uint8_t n;
  if (!touchReadRegs(0x02, &n, 1)) { touchErrors++; return false; }
  if ((n & 0x0F) == 0) return false;
  uint8_t b[4];
  if (!touchReadRegs(0x03, b, 4)) { touchErrors++; return false; }
  touchFinger++;
  uint8_t b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
  int px = ((b0 & 0x0F) << 8) | b1;
  int py = ((b2 & 0x0F) << 8) | b3;
  // The touch layer reports in the panel's own direction; turn it like the picture.
  switch (SCREEN_ROTATION & 3) {
    case 0: x = px; y = py; break;
    case 1: x = py; y = S - 1 - px; break;
    case 2: x = S - 1 - px; y = S - 1 - py; break;
    default: x = S - 1 - py; y = px; break;
  }
  if (TOUCH_DEBUG) Serial.printf("touch raw %d,%d -> %d,%d\n", px, py, x, y);
  return true;
}

// =====================================================================
// Screen state
// =====================================================================
float shownMph = 0;
int numberMph = 0;
float tripMaxMph = 0;
float altSmoothM = NAN;
int altShown = 0;
float batteryV = 4.0f;
bool lowWarned = false;
unsigned long emptySince = 0;

String toastText;
unsigned long toastUntil = 0;
void toast(const char *s, unsigned long ms = 1600) { toastText = s; toastUntil = millis() + ms; }

// Settings UI
// Settings pages, in order. They wrap around.
enum { P_UNITS, P_GAUGE, P_LAYOUT, P_TRIP, P_BRIGHT, P_ELEV, P_THEME, P_NIGHT, P_BIKE, P_WIFI, P_HUB, P_AUTOOFF, P_POWER, PAGES };
bool settingsOpen = false;
int page = 0;
float viewX = 0, dragX = 0;
unsigned long lastTouchMs = 0;
unsigned long sweepStartMs = 0;   // start-up sweep of the dial
bool infoOpen = false;            // info screens (swipe left from the speedometer)
int infoPage = 0;
const int INFO_PAGES = 4;         // Trip, Performance, Rides, GPS & device
int waitingRides = 0;             // rides not uploaded yet (refreshed every few seconds)
unsigned long lastTapMs = 0;      // for double-tap (Speed Test: reset MAX)

// Touch gesture state
bool pressed = false, used = false;
int holdKind = 0;
unsigned long holdBlockUntil = 0;  // no new button holds until then (see pageHoldDone)                  // 0 none, 1 open settings, 2 round button on a page
int startX = 0, startY = 0, lastX = 0;
unsigned long pressMs = 0;
const int BTN_Y = C + 128;

bool pageHasButton(int p) { return p == P_TRIP || p == P_WIFI || p == P_HUB || p == P_POWER; }
float pageHoldSecs(int p) { return p == P_POWER || (p == P_HUB && netHubState() == HUB_LINKED) ? 2.0f : 1.5f; }
const char *pageButtonLabel(int p) {
  if (p == P_POWER) return "Off";
  if (p == P_WIFI) return netPortalReady() ? "Stop" : netPortalActive() ? "Wait" : "Set up";
  if (p == P_HUB) return netHubState() == HUB_LINKED ? "Unlink" : netHubState() == HUB_NONE ? "Link" : "Cancel";
  return "Reset";
}
// Pages that wait for the rider's phone don't close by themselves after 10 s.
bool pageBusy() {
  return (page == P_WIFI && netPortalActive()) || (page == P_HUB && (netHubState() == HUB_GETTING_CODE || netHubState() == HUB_SHOW_CODE));
}

void powerOff(const char *why);

void pageTap(int p) {
  switch (p) {
    case P_UNITS: useMph = !useMph; break;
    case P_GAUGE: scaleChoice = (scaleChoice + 1) % (SCALE_COUNT + 1); break;
    case P_LAYOUT: layout = (layout + 1) % LAYOUTS; break;
    case P_BRIGHT: brightness = (brightness + 1) % 4; applyBrightness(); break;
    case P_ELEV: showAlt = !showAlt; break;
    case P_THEME: themeChoice = (themeChoice + 1) % (THEME_COUNT + 1); break;
    case P_NIGHT: nightChoice = (nightChoice + 1) % NIGHT_COUNT; break;
    case P_AUTOOFF: autoOffChoice = (autoOffChoice + 1) % AUTO_OFF_COUNT; break;
    case P_BIKE:
      if (netHubState() != HUB_LINKED) toast("Link RuckusHub first");
      else if (netBikeCount() == 0) toast("No bikes in your garage");
      else netSelectNextBike();
      return;
    case P_WIFI:
      if (netPortalActive()) return;
      if (!netWifiConfigured()) toast("Hold Set up first");
      else netSetWifiOn(!netWifiOn());
      return;
    default: return;
  }
  saveSettings();
}
void pageHoldDone(int p) {
  if (p == P_TRIP) { tripMaxMph = 0; toast("Trip max reset"); }
  if (p == P_POWER) powerOff("Turning off...");
  if (p == P_WIFI) { if (netPortalReady()) netStopPortal(); else if (!netPortalActive()) netStartPortal(); }
  if (p == P_HUB) {
    int h = netHubState();
    if (h == HUB_LINKED) { netUnlink(); toast("Unlinked"); }
    else if (h == HUB_NONE) { if (netWifiConnected()) netLink(); else toast("Connect Wi-Fi first", 2500); }
    else netCancelLink();
  }
}

// `now` is the loop's time for this frame. Using one clock reading for the whole frame
// matters: with a fresher millis() here, "time since last touch" could come out
// negative, wrap around to a huge number and close the settings at once.
void handleTouch(unsigned long now) {
  int x = lastX, y = startY;
  static int missed = 0;
  bool down = readTouch(x, y);
  // The touch chip sometimes skips a reading while the finger is still down.
  // Only count it as lifted after 4 empty readings in a row (about 0.1 s).
  if (down) missed = 0;
  else if (pressed && ++missed < 4) { down = true; x = lastX; y = startY; }
  if (down && !pressed) {                                   // finger down
    pressed = true; used = false;
    startX = lastX = x; startY = y; pressMs = now; lastTouchMs = now;
    holdKind = 0;
    if (infoOpen) {
      if (infoPage == 0) holdKind = 3;                       // hold on Trip = reset trip
    } else if (!settingsOpen) {
      holdKind = riding ? 4 : 1;      // 4 = holding while riding (message after 0.5 s)
    } else if (pageHasButton(page) && abs(x - C) < 56 && abs(y - BTN_Y) < 56 && (long)(now - holdBlockUntil) >= 0) {
      holdKind = 2;
    }
  } else if (down && pressed) {                             // finger moving
    lastX = x; lastTouchMs = now;
    if (abs(x - startX) > 20 || abs(y - startY) > 20) holdKind = 0;
    if (holdKind == 1 && riding) holdKind = 4;
    if (holdKind == 4 && now - pressMs >= 500) { holdKind = 0; toast("Stop to open settings"); }
    if (holdKind == 1 && now - pressMs >= 2000) {
      settingsOpen = true; page = 0; viewX = 0; dragX = 0; holdKind = 0; used = true;
    }
    if (holdKind == 3 && now - pressMs >= 2000) {
      holdKind = 0; used = true;
      resetTrip();
      toast("Trip reset");
    }
    if (holdKind == 2 && now - pressMs >= pageHoldSecs(page) * 1000) {
      holdKind = 0; used = true;
      holdBlockUntil = now + 2500;
      pageHoldDone(page);
    }
  } else if (!down && pressed) {                            // finger up
    pressed = false; lastTouchMs = now;
    if (settingsOpen && !used) {
      int dx = lastX - startX;
      // Swipe pages; they wrap around (Units <-> Power). When wrapping, start the
      // slide from just beyond the end so it still moves the way the finger did.
      // Pages change instantly (a sliding page tears on this screen). They wrap around.
      if (dx < -60) page = (page + 1) % PAGES;
      else if (dx > 60) page = (page + PAGES - 1) % PAGES;
      else if (abs(dx) < 12 && now - pressMs < 500 &&
               !(pageHasButton(page) && abs(startX - C) < 56 && abs(startY - BTN_Y) < 56)) pageTap(page);
    } else if (infoOpen && !used) {
      int dx = lastX - startX;
      if (dx < -60 && infoPage < INFO_PAGES - 1) infoPage++;
      else if (dx > 60) { if (infoPage > 0) infoPage--; else infoOpen = false; }
    } else if (!settingsOpen && !used) {
      int dx = lastX - startX;
      if (dx < -60) { infoOpen = true; infoPage = 0; }           // swipe left: info screens
      else if (layout == 2 && abs(dx) < 12 && now - pressMs < 350) {
        if (lastTapMs && now - lastTapMs < 450) {                  // double-tap: reset Speed Test MAX
          testMaxMph = 0; lastTapMs = 0; toast("MAX reset");
        } else {
          lastTapMs = now;
        }
      }
    }
    dragX = 0;
    holdKind = 0;
  }
}

// =====================================================================
// Drawing the screens
// =====================================================================
void ring(int r, float frac, uint16_t c, int w) {
  if (frac <= 0) return;
  aaRingArc(C, C, r, w, -90, 360 * min(frac, 1.0f), c);
}

void drawBattery(int cx, int y) {
  int pct = batteryPct;
  uint16_t c = pct <= 10 && !charging ? col.z2 : pct <= 20 && !charging ? col.warn : col.sub;
  char buf[8];
  snprintf(buf, sizeof(buf), "%d%%", pct);
  int tw = textWidth(buf, AA_24);
  int x0 = cx - (38 + tw) / 2;
  gfx->drawRect(x0, y - 14, 28, 14, c);
  gfx->drawRect(x0 + 1, y - 13, 26, 12, c);
  gfx->fillRect(x0 + 28, y - 10, 3, 6, c);
  gfx->fillRect(x0 + 3, y - 11, max(1, 22 * pct / 100), 8, c);
  if (charging) {   // lightning bolt cut out of the battery (same shape as the simulator)
    uint16_t k = col.light ? C565(0xffffff) : C565(0x000000);
    int ax = x0 + 16, ay = y - 15, bx = x0 + 10, by = y - 6, cx2 = x0 + 14, cy = y - 6;
    int dx = x0 + 12, dy = y + 1, ex = x0 + 19, ey = y - 9, fx = x0 + 15, fy = y - 9;
    gfx->fillTriangle(ax, ay, bx, by, cx2, cy, k);
    gfx->fillTriangle(ax, ay, cx2, cy, fx, fy, k);
    gfx->fillTriangle(cx2, cy, dx, dy, ex, ey, k);
    gfx->fillTriangle(cx2, cy, ex, ey, fx, fy, k);
  }
  leftText(buf, x0 + 38, y, AA_24, c);
  if (rideRecording()) aaDisc(x0 - 14, y - 7, 5, col.z2);   // red dot: recording a ride
}

// Wi-Fi signal: three arcs over a dot, lit by signal strength. Hidden when Wi-Fi is off.
void drawWifi(int x, int y) {
  if (!netWifiConfigured() || !netWifiOn()) return;
  int bars = netWifiBars();
  uint16_t on = netUploading() ? col.ok : col.sub;
  aaDisc(x, y - 2, 2.4f, bars > 0 ? on : col.dim);
  const float r[3] = {5.5f, 10, 14.5f};
  for (int i = 0; i < 3; i++) aaRingArc(x, y - 2, r[i], 2.4f, -135, 90, bars > i ? on : col.dim);
}

// The satellite dot and count, with the Wi-Fi icon after it.
void drawSats(int y) {
  char buf[16];
  snprintf(buf, sizeof(buf), "%d sats", satellites);
  int w = textWidth(buf, AA_24);
  bool wifi = netWifiConfigured() && netWifiOn();
  int total = 18 + w + (wifi ? 30 : 0);      // dot + text (+ gap and icon), centred as one group
  int x0 = C - total / 2;
  aaDisc(x0 + 6, y - 8, 6, haveFix ? col.ok : col.warn);
  leftText(buf, x0 + 18, y, AA_24, col.sub);
  if (wifi) drawWifi(x0 + 18 + w + 16, y);
}

void drawHoldOverlay();
void drawGauge() {
  memcpy(gfx->getFramebuffer(), bgGauge, FRAME_BYTES);
  const bool ok = haveFix;
  const float k = unitK();
  const int maxv = builtMax;
  char buf[24];

  // Start-up sweep: the arc runs to full and back in about 1.4 s
  float sweepF = -1;
  unsigned long st = millis() - sweepStartMs;
  if (sweepStartMs && st < 1400) {
    float t = st / 700.0f;
    sweepF = t < 1 ? 1 - (1 - t) * (1 - t) : 1 - (t - 1) * (t - 1);
  }
  bool showArc = ok || sweepF >= 0;
  float frac = sweepF >= 0 ? sweepF : constrain(shownMph * k / maxv, 0.0f, 1.0f);
  uint16_t zc = frac < 0.6f ? col.z0 : frac < 0.85f ? col.z1 : col.z2;
  if (showArc && frac >= 0.6f) {
    float strength = 0.4f + 0.5f * (frac - 0.6f) / 0.4f;
    if (frac >= 0.85f) strength *= 0.75f + 0.25f * sinf(millis() / 1000.0f * 2 * PI * 1.5f);  // red: pulse
    aaGlow(SWEEP * frac, zc, strength);
  }
  if (showArc && frac > 0.003f) aaArc(SWEEP * frac, zc);
  if (tripMaxMph > 0 && sweepF < 0) {
    float a = radians(ARC_START + SWEEP * min(1.0f, tripMaxMph * k / maxv));
    aaLine(C + cosf(a) * (ARC_OUT + 2), C + sinf(a) * (ARC_OUT + 2), C + cosf(a) * (ARC_IN - 6), C + sinf(a) * (ARC_IN - 6), 3, col.num);
  }

  drawSats(124);             // low enough to clear the dial numbers (e.g. 60 on a 100 dial)
  drawBattery(C, 154);

  if (sweepF >= 0) {
    snprintf(buf, sizeof(buf), "%d", (int)roundf(sweepF * maxv));
    centerText(buf, C, C + 62, AA_SPEED, col.num);
    centerText(useMph ? "MPH" : "KM/H", C, C + 108, AA_34, col.unit);
  } else if (ok) {
    snprintf(buf, sizeof(buf), "%d", numberMph);
    centerText(buf, C, C + 62, AA_SPEED, col.num);
    centerText(useMph ? "MPH" : "KM/H", C, C + 108, AA_34, col.unit);
  } else {
    centerText("--", C, C + 50, AA_SPEED, col.dim);
    centerText("Searching for satellites", C, C + 104, AA_28, col.warn);
  }

  snprintf(buf, sizeof(buf), "MAX %d", (int)roundf(tripMaxMph * k));
  centerText(buf, C, C + 160, AA_28, col.sub);

  if (showAlt) {
    if (ok && !isnan(altSmoothM)) snprintf(buf, sizeof(buf), "%d %s", altShown, useMph ? "FT" : "M");
    else snprintf(buf, sizeof(buf), "-- %s", useMph ? "FT" : "M");
    int w = textWidth(buf, AA_24);
    int x0 = C - (w + 26) / 2, yb = C + 196;
    gfx->fillTriangle(x0, yb, x0 + 9, yb - 16, x0 + 18, yb, col.label);
    gfx->fillTriangle(x0 + 10, yb, x0 + 16, yb - 11, x0 + 22, yb, col.label);
    leftText(buf, x0 + 26, yb, AA_24, col.label);
  }

  drawHoldOverlay();
}

// "Hold for settings" ring while the finger is down
void drawHoldOverlay() {
  if (!(pressed && (holdKind == 1 || holdKind == 3))) return;
  if (millis() - pressMs < 250) return;                 // don't flash on a quick tap or swipe
  float f = min(1.0f, (millis() - pressMs) / 2000.0f);
  aaDisc(C, C, 190, col.light ? C565(0xffffff) : C565(0x000000));
  ring(150, 1, col.track, 10);
  ring(150, f, holdKind == 3 ? col.z2 : col.num, 10);
  centerText(holdKind == 3 ? "Hold to reset trip" : "Hold for settings", C, C + 10, AA_28, col.num);
}

// Speed Test layout: speed to two decimals, straight from each GPS reading, and the MAX.
void drawSpeedTest() {
  memcpy(gfx->getFramebuffer(), bgPlain, FRAME_BYTES);
  const bool ok = haveFix;
  const float k = unitK();
  char buf[32];
  drawSats(84);
  drawBattery(C, 114);
  if (ok) {
    snprintf(buf, sizeof(buf), "%.2f", gpsMph * k);
    centerText(buf, C, C + 52, AA_SPEED, col.num);
    centerText(useMph ? "MPH" : "KM/H", C, C + 96, AA_34, col.unit);
  } else {
    centerText("--.--", C, C + 52, AA_SPEED, col.dim);
    centerText("Searching for satellites", C, C + 96, AA_28, col.warn);
  }
  centerText("MAX", C, C + 128, AA_24, col.label);
  snprintf(buf, sizeof(buf), "%.2f", testMaxMph * k);
  centerText(buf, C, C + 192, AA_VAL80, col.z1);
  drawHoldOverlay();
}

// ---- Info screens ----
void infoRow(const char *label, const char *value, int y) {
  leftText(label, C - 150, y, AA_28, col.label);
  leftText(value, C + 150 - textWidth(value, AA_34), y, AA_34, col.num);
}
void fmtDuration(char *out, size_t n, float secs) {
  unsigned long t = (unsigned long)secs;
  snprintf(out, n, "%lu:%02lu:%02lu", t / 3600, (t / 60) % 60, t % 60);
}
void fmtSecs(char *out, size_t n, float s) {
  if (s <= 0) snprintf(out, n, "--");
  else snprintf(out, n, "%.2f s", s);
}
const char *compass(float deg) {
  static const char *pts[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  return pts[((int)((deg + 22.5f) / 45.0f)) % 8];
}

// Rides page: the ride being recorded, the last four rides and the upload state.
RideInfo rideCache[4];
int rideCacheN = 0;
unsigned long rideCacheMs = 0;

void drawRidesPage(int Y0, int DY) {
  static const char *MON[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  if (!rideCacheMs || millis() - rideCacheMs > 3000) { rideCacheN = ridesList(rideCache, 4); rideCacheMs = millis(); }
  char a[32], b[32];
  if (rideRecording()) { fmtDuration(b, sizeof(b), rideSeconds()); infoRow("Recording", b, Y0); }
  else infoRow("Recording", "--", Y0);
  for (int i = 0; i < 4; i++) {
    if (i >= rideCacheN) { if (i == 0) infoRow("No rides yet", "", Y0 + DY); continue; }
    const RideInfo &r = rideCache[i];
    int mo = atoi(r.start + 5), day = atoi(r.start + 8);
    snprintf(a, sizeof(a), "%s %d", MON[constrain(mo, 1, 12) - 1], day);
    const char *st = r.state == RIDE_SENT ? "sent" : r.state == RIDE_REFUSED ? "refused" : "waiting";
    snprintf(b, sizeof(b), "%.1f %s  %s", r.distM / (useMph ? 1609.344f : 1000.0f), useMph ? "mi" : "km", st);
    infoRow(a, b, Y0 + (i + 1) * DY);
  }
  if (netHubState() != HUB_LINKED) strcpy(a, "Link RuckusHub to upload");
  else if (netUploading()) strcpy(a, "Uploading...");
  else if (waitingRides) snprintf(a, sizeof(a), "%d waiting for Wi-Fi", waitingRides);
  else strcpy(a, "All rides uploaded");
  centerText(a, C, Y0 + 4 * DY + 40, AA_24, col.dim);
}

void drawInfo() {
  memcpy(gfx->getFramebuffer(), bgPlain, FRAME_BYTES);
  const float k = unitK();
  const char *u = useMph ? "mph" : "km/h";
  char a[32], b[32], c[32], d[32], e[32];
  const int Y0 = C - 62, DY = 48;
  const char *titles[] = {"Trip", "Performance", "Rides", "GPS & device"};
  centerText(titles[infoPage], C, 128, AA_34, col.label);
  for (int i = 0; i < INFO_PAGES; i++) {
    int cx = C + (i - (INFO_PAGES - 1) / 2.0f) * 20;
    aaDisc(cx, 88, i == infoPage ? 6 : 5, i == infoPage ? col.num : col.dim);
  }
  if (infoPage == 0) {
    snprintf(a, sizeof(a), "%.2f %s", tripMiles * (useMph ? 1.0 : 1.609344), useMph ? "mi" : "km");
    fmtDuration(b, sizeof(b), movingSecs);
    float avg = movingSecs > 1 ? (float)(tripMiles / (movingSecs / 3600.0f)) : 0;
    snprintf(c, sizeof(c), "%.1f %s", avg * k, u);
    snprintf(d, sizeof(d), "%.1f %s", tripMaxMph * k, u);
    snprintf(e, sizeof(e), "%d %s", (int)roundf(useMph ? climbM * 3.28084f : climbM), useMph ? "ft" : "m");
    infoRow("Distance", a, Y0);
    infoRow("Moving time", b, Y0 + DY);
    infoRow("Average", c, Y0 + 2 * DY);
    infoRow("Max speed", d, Y0 + 3 * DY);
    infoRow("Climbed", e, Y0 + 4 * DY);
    centerText("Hold to reset trip", C, Y0 + 4 * DY + 40, AA_24, col.dim);
  } else if (infoPage == 1) {
    fmtSecs(a, sizeof(a), accBest1);
    fmtSecs(b, sizeof(b), accLast1);
    fmtSecs(c, sizeof(c), accBest2);
    fmtSecs(d, sizeof(d), accLast2);
    snprintf(e, sizeof(e), "%.1f %s", allTimeMaxMph * k, u);
    infoRow(useMph ? "Best 0-30" : "Best 0-50", a, Y0);
    infoRow(useMph ? "Last 0-30" : "Last 0-50", b, Y0 + DY);
    infoRow(useMph ? "Best 0-60" : "Best 0-100", c, Y0 + 2 * DY);
    infoRow(useMph ? "Last 0-60" : "Last 0-100", d, Y0 + 3 * DY);
    infoRow("All-time max", e, Y0 + 4 * DY);
    centerText(accArmed && !accLaunchMs ? "Ready: timing starts when you move" : "Stop for 1 s to time a run", C, Y0 + 4 * DY + 40, AA_24, col.dim);
  } else if (infoPage == 2) {
    drawRidesPage(Y0, DY);
  } else {
    snprintf(a, sizeof(a), "%d  %s", satellites, !haveFix ? "no fix" : fixQuality == 2 ? "SBAS" : "fix");
    snprintf(b, sizeof(b), "%.1f Hz  HDOP %.1f", gpsRateHz, hdop);
    if (courseDeg >= 0) snprintf(c, sizeof(c), "%s  %d", compass(courseDeg), (int)roundf(courseDeg));
    else snprintf(c, sizeof(c), "--");
    snprintf(d, sizeof(d), "%s UTC", utcText);
    snprintf(e, sizeof(e), "%.2f V  %d%%", batteryV, batteryPct);
    infoRow("Satellites", a, Y0);
    infoRow("GPS", b, Y0 + DY);
    infoRow("Heading", c, Y0 + 2 * DY);
    infoRow("Clock", d, Y0 + 3 * DY);
    infoRow("Battery", e, Y0 + 4 * DY);
    snprintf(a, sizeof(a), "v" FW_VERSION "   %s", netHostname() + 10);   // "Speedo-4F2A"
    centerText(a, C, Y0 + 4 * DY + 40, AA_24, col.dim);
  }
  // Current speed always visible at the bottom
  snprintf(a, sizeof(a), "%d %s", numberMph, useMph ? "MPH" : "KM/H");
  centerText(haveFix ? a : "-- ", C, S - 30, AA_28, col.sub);
  drawHoldOverlay();
}

// Digits layout: one huge number, coloured by zone, with the essentials around it.
void drawDigits() {
  memcpy(gfx->getFramebuffer(), bgPlain, FRAME_BYTES);
  const bool ok = haveFix;
  const float k = unitK();
  char buf[32];

  drawSats(84);
  drawBattery(C, 114);

  if (ok) {
    float frac = constrain(shownMph * k / builtMax, 0.0f, 1.0f);
    uint16_t nc = frac < 0.6f ? col.num : frac < 0.85f ? col.z1 : col.z2;
    snprintf(buf, sizeof(buf), "%d", numberMph);
    centerText(buf, C, C + 88, AA_HUGE, nc);
    centerText(useMph ? "MPH" : "KM/H", C, C + 134, AA_34, col.unit);
  } else {
    centerText("--", C, C + 70, AA_HUGE, col.dim);
    centerText("Searching for satellites", C, C + 134, AA_28, col.warn);
  }

  if (showAlt) {
    if (ok && !isnan(altSmoothM)) snprintf(buf, sizeof(buf), "MAX %d   %d %s", (int)roundf(tripMaxMph * k), altShown, useMph ? "FT" : "M");
    else snprintf(buf, sizeof(buf), "MAX %d   -- %s", (int)roundf(tripMaxMph * k), useMph ? "FT" : "M");
  } else {
    snprintf(buf, sizeof(buf), "MAX %d", (int)roundf(tripMaxMph * k));
  }
  centerText(buf, C, C + 180, AA_28, col.sub);
  drawHoldOverlay();
}

void pageText(int p, char *val, char *sub, char *hint) {
  sub[0] = 0;
  strcpy(hint, "Tap to change");
  switch (p) {
    case P_UNITS: strcpy(val, useMph ? "MPH" : "KM/H"); strcpy(hint, "Tap to switch"); break;
    case P_GAUGE:
      if (scaleChoice == SCALE_AUTO) { strcpy(val, "AUTO"); sprintf(sub, "Now 0-%d", gaugeMax()); }
      else sprintf(val, "%d", SCALES[scaleChoice]);
      break;
    case P_LAYOUT: {
      const char *names[] = {"DIAL", "DIGITS", "SPEED TEST"};
      const char *subs[] = {"Arc gauge", "One big number", "##.## with MAX"};
      strcpy(val, names[layout]); strcpy(sub, subs[layout]); break;
    }
    case P_TRIP: sprintf(val, "%d", (int)roundf(tripMaxMph * unitK())); strcpy(sub, useMph ? "MPH" : "KM/H"); strcpy(hint, "Hold to reset"); break;
    case P_BRIGHT: strcpy(val, BRIGHT_NAMES[brightness]); if (brightness == 0) sprintf(sub, "Now: %s", autoBrightName()); break;
    case P_ELEV: strcpy(val, showAlt ? "SHOW" : "HIDE"); strcpy(sub, useMph ? "In feet" : "In metres"); break;
    case P_THEME:
      if (themeChoice == THEME_AUTO) { strcpy(val, "AUTO"); sprintf(sub, "Now: %s", THEMES[activeTheme()].name); }
      else { strcpy(val, THEMES[themeChoice].name); for (char *q = val; *q; q++) *q = toupper(*q); }
      break;
    case P_BIKE:
      if (netHubState() != HUB_LINKED) { strcpy(val, "NO BIKE"); strcpy(sub, "Link RuckusHub first"); strcpy(hint, "Rides save without a bike"); }
      else {
        netSelectedBikeLabel(val, 24);
        strcpy(sub, netBikeCount() ? "New rides go to this bike" : "No bikes in your garage");
      }
      break;
    case P_WIFI: {
      char ss[33];
      netWifiSsid(ss, sizeof(ss));
      if (!netWifiConfigured()) { strcpy(val, "NOT SET"); strcpy(sub, "Set up from your phone"); strcpy(hint, "Hold to set up"); }
      else if (!netWifiOn()) { strcpy(val, "OFF"); snprintf(sub, 32, "%.26s", ss); strcpy(hint, "Tap to turn on"); }
      else if (netWifiConnected()) {
        int b = netWifiBars();
        strcpy(val, "ON");
        snprintf(sub, 32, "%.20s  %s", ss, b >= 3 ? "strong" : b == 2 ? "good" : "weak");
        strcpy(hint, "Tap to turn off");
      } else { strcpy(val, "ON"); snprintf(sub, 32, "Looking for %.18s", ss); strcpy(hint, "Tap to turn off"); }
      break;
    }
    case P_HUB: {
      char msg[48];
      netHubMessage(msg, sizeof(msg));
      int h = netHubState();
      if (h == HUB_LINKED) {
        netHubName(val, 24);
        if (netUploading()) strcpy(sub, "Uploading a ride...");
        else if (waitingRides) snprintf(sub, 32, "%d ride%s to upload", waitingRides, waitingRides == 1 ? "" : "s");
        else snprintf(sub, 32, "%.31s", msg[0] ? msg : "All rides uploaded");
        strcpy(hint, "Hold 2 s to unlink");
      } else if (h == HUB_NONE) {
        strcpy(val, "NOT LINKED");
        snprintf(sub, 32, "%.31s", msg[0] ? msg : "Link to upload your rides");
        strcpy(hint, "Hold to link");
      } else if (h == HUB_GETTING_CODE) {
        strcpy(val, "...");
        strcpy(sub, "Getting a code");
        strcpy(hint, "Hold to cancel");
      } else {
        strlcpy(val, netHubCode(), 24);
        strcpy(sub, "Type it at ruckushub.me/link");
        strcpy(hint, "Hold to cancel");
      }
      break;
    }
    case P_NIGHT:
      if (nightChoice == 0) strcpy(val, "SUNSET");
      else sprintf(val, "%d HOUR%s", (int)NIGHT_AFTER_H[nightChoice], nightChoice == 1 ? "" : "S");
      if (themeChoice != THEME_AUTO) strcpy(sub, "Used when Theme is Auto");
      else sprintf(sub, "%sNow: %s", nightChoice ? "After sunset. " : "", isNightNow() ? "Night" : "Day");
      break;
    case P_AUTOOFF:
      if (AUTO_OFF_MIN[autoOffChoice] == 0) { strcpy(val, "NEVER"); strcpy(sub, "Stays on until you turn it off"); }
      else { sprintf(val, "%d MIN", AUTO_OFF_MIN[autoOffChoice]); strcpy(sub, "Stopped and untouched"); }
      break;
    case P_POWER: sprintf(val, "%d%%", batteryPct); sprintf(sub, "%s  %.2f V", charging ? (batteryPct >= 100 ? "Charged" : "Charging") : "On battery", batteryV); strcpy(hint, "Hold 2 s to turn off"); break;
  }
}

const char *PAGE_NAMES[] = {"Units", "Gauge top speed", "Layout", "Trip max", "Brightness", "Elevation", "Theme",
                            "Night theme", "Bike", "Wi-Fi", "RuckusHub", "Auto off", "Power"};

// Big value font: the large fonts only have capitals, digits and a few signs.
const AAFont &valueFont(const char *val) {
  for (const char *q = val; *q; q++)
    if (!strchr(" %-.0123456789:ABCDEFGHIJKLMNOPQRSTUVWXYZ", *q)) return AA_34;
  int len = strlen(val);
  const AAFont &f = len > 6 ? AA_VAL80 : len > 4 ? AA_VAL100 : AA_VAL120;
  return textWidth(val, f) <= 380 ? f : AA_34;
}

// Wi-Fi set-up running: tell the rider what to join on their phone.
void drawPortalText(int ox) {
  char buf[40];
  if (!netPortalReady()) {
    centerText("Starting Wi-Fi set-up...", C + ox, 222, AA_34, col.num);
    centerText("Looking for nearby networks", C + ox, 262, AA_24, col.label);
    return;
  }
  centerText("On your phone, join this Wi-Fi:", C + ox, 184, AA_24, col.label);
  centerText(netPortalSsid(), C + ox, 222, AA_34, col.num);
  snprintf(buf, sizeof(buf), "Password  %s", netPortalPass());
  centerText(buf, C + ox, 260, AA_34, col.num);
  centerText("A page opens (or go to 192.168.4.1)", C + ox, 296, AA_24, col.label);
}

void drawSettings() {
  memcpy(gfx->getFramebuffer(), bgPlain, FRAME_BYTES);
  char val[24], sub[32], hint[32];
  for (int p = 0; p < PAGES; p++) {
    int ox = (int)(p * S - viewX);
    if (abs(ox) >= S) continue;
    pageText(p, val, sub, hint);
    centerText(PAGE_NAMES[p], C + ox, 140, AA_34, col.label);
    bool btn = pageHasButton(p);
    int vy = btn ? C + 18 : C + 38;
    if (p == P_WIFI && netPortalActive()) {
      drawPortalText(ox);
      strcpy(hint, netPortalReady() ? "Hold to stop" : "Please wait");
    } else {
      const AAFont &vf = valueFont(val);
      centerText(val, C + ox, &vf == &AA_34 ? vy - 14 : vy, vf, col.num);
      if (sub[0]) centerText(sub, C + ox, vy + 40, AA_28, col.label);
    }
    if (btn) {
      float held = (pressed && holdKind == 2 && p == page) ? min(1.0f, (millis() - pressMs) / (pageHoldSecs(p) * 1000.0f)) : 0;
      aaDisc(C + ox, BTN_Y, 44, col.track);
      aaRingArc(C + ox, BTN_Y, 44, 2, -90, 360, col.dim);
      if (held > 0) aaRingArc(C + ox, BTN_Y, 44, 6, -90, 360 * held, col.z2);  // progress ring
      centerText(pageButtonLabel(p), C + ox, BTN_Y + 9, AA_28, col.num);
      centerText(hint, C + ox, BTN_Y + 72, AA_24, col.label);
    } else {
      centerText(hint, C + ox, C + 128, AA_28, col.warn);
    }
  }
  for (int i = 0; i < PAGES; i++) {
    int cx = C + (i - (PAGES - 1) / 2.0f) * 20;
    aaDisc(cx, 88, i == page ? 6 : 5, i == page ? col.num : col.dim);
  }
  long idleSigned = (long)(millis() - lastTouchMs);
  unsigned long idle = idleSigned > 0 ? (unsigned long)idleSigned : 0;
  if (!pressed && idle > 7000 && !pageBusy()) {
    char buf[20];
    snprintf(buf, sizeof(buf), "Closing in %lu", (10000 - min(idle, 10000UL) + 999) / 1000);
    centerText(buf, C, S - 34, AA_24, col.dim);
  }
}

void drawToast() {
  if (millis() >= toastUntil) return;
  int w = 300, h = 50, x = C - w / 2, y = S - 118;
  gfx->fillRoundRect(x, y, w, h, 25, col.panel);
  centerText(toastText.c_str(), C, y + 34, AA_28, col.num);
}

// The picture is sent to the screen by a task on the other core (core 0), from its own
// copy, so the next picture can be drawn while this one is still being sent.
uint16_t *sendBuf = nullptr;
SemaphoreHandle_t frameReady = nullptr, frameSent = nullptr;

void pushTask(void *) {
  for (;;) {
    xSemaphoreTake(frameReady, portMAX_DELAY);
    display_push(sendBuf);
    if (pendingBrightness >= 0) { display_brightness((uint8_t)pendingBrightness); pendingBrightness = -1; }
    xSemaphoreGive(frameSent);
  }
}

void startPushTask() {
  sendBuf = (uint16_t *)ps_malloc(FRAME_BYTES);
  frameReady = xSemaphoreCreateBinary();
  frameSent = xSemaphoreCreateBinary();
  xSemaphoreGive(frameSent);
  xTaskCreatePinnedToCore(pushTask, "push", 4096, nullptr, 2, nullptr, 0);
}

void pushFrame() {
  xSemaphoreTake(frameSent, portMAX_DELAY);       // wait until the last picture is out
  memcpy(sendBuf, gfx->getFramebuffer(), FRAME_BYTES);
  xSemaphoreGive(frameReady);
}

// Send and wait until it's on the screen (before sleeping, start-up screen).
void pushFrameSync() {
  pushFrame();
  xSemaphoreTake(frameSent, portMAX_DELAY);
  xSemaphoreGive(frameSent);
}

void showMessage(const char *big, const char *small) {
  memcpy(gfx->getFramebuffer(), bgPlain, FRAME_BYTES);
  centerText(big, C, C - 4, AA_34, col.num);
  if (small) centerText(small, C, C + 34, AA_28, col.label);
  pushFrameSync();
}

void powerOff(const char *why) {
  settingsOpen = false;
  if (allTimeMaxMph < tripMaxMph) allTimeMaxMph = tripMaxMph;
  saveSettings();
  showMessage(why, rideRecording() ? "Saving ride" : "Saving trip");
  rideStop();
  netStop();
  delay(1000);
  gpsBackupMode();
  delay(100);
  display_sleep();
  goToSleep();
}

// =====================================================================
// Setup and loop
// =====================================================================
void setup() {
  checkWakeReason();   // while "off", most timer wake-ups end here (back to sleep)

  Serial.begin(115200);
  delay(300);
  Serial.println("\nRuckusHub GPS Speedometer v" FW_VERSION);
  loadSettings();

  uint8_t id = display_init();
  Serial.printf("Screen chip: %s\n", id == DISPLAY_ID_SH8601 ? "SH8601" : "CO5300");
  gfx = new Arduino_Canvas(S, S, nullptr);
  bgGauge = (uint16_t *)ps_malloc(FRAME_BYTES);
  bgPlain = (uint16_t *)ps_malloc(FRAME_BYTES);
  if (!gfx->begin(GFX_SKIP_OUTPUT_BEGIN) || !gfx->getFramebuffer() || !bgGauge || !bgPlain) {
    Serial.println("Not enough memory for the screen. Is PSRAM set to OPI PSRAM?");
    while (true) delay(1000);
  }
  startPushTask();
  if (!sendBuf) {
    Serial.println("Not enough memory for the screen. Is PSRAM set to OPI PSRAM?");
    while (true) delay(1000);
  }
  gfx->setRotation(SCREEN_ROTATION);
  calibratePixelMap();
  buildArcTable();
  buildGlowTable();
  Serial.printf("Pixel map: base %ld, x step %ld, y step %ld; dial ring %d pixels\n", (long)pmBase, (long)pmStepX, (long)pmStepY, arcCount);
  applyBrightness();

  buildBackgrounds();
  memcpy(gfx->getFramebuffer(), bgPlain, FRAME_BYTES);
  centerText("RuckusHub", C, C - 52, AA_34, C565(0xff6a13));
  centerText("GPS", C, C + 12, AA_VAL80, col.ok);
  centerText("Speedometer", C, C + 52, AA_28, col.label);
  centerText("v" FW_VERSION, C, C + 110, AA_24, col.dim);
  pushFrameSync();

  Wire.begin(TOUCH_SDA, TOUCH_SCL, 300000);  // same speed as Waveshare's driver
  Wire.beginTransmission(TOUCH_ADDR);   // touch controller to normal mode
  Wire.write(0x00);
  Wire.write(0x00);
  Wire.endTransmission();

  batteryV = readBattery();
  charging = bootCharging;
  updateBattery(batteryV, 0, millis());

  // Wake the GPS if it was asleep (any byte on its RX line), then find it
  GPS.setRxBufferSize(2048);
  GPS.begin(38400, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
  for (int i = 0; i < 8; i++) GPS.write(0xFF);
  GPS.flush();
  delay(300);
  const long bauds[] = {38400, 115200, 9600};
  for (long b : bauds) {
    if (tryBaud(b)) { gpsBaud = b; break; }
  }
  if (gpsBaud) {
    Serial.printf("GPS found at %ld baud\n", gpsBaud);
    gpsSetup10Hz();
  } else {
    Serial.println("No GPS data: check the wiring");
    GPS.begin(38400, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
  }
  ridesBegin();               // the very first start prepares the memory (a few seconds)
  netBegin(FW_VERSION);
  waitingRides = ridesWaiting();
  lastTouchMs = millis();
  sweepStartMs = millis();   // dial sweep right after start-up
}

// Auto off: after the chosen minutes stopped and untouched, with a 30 s warning (any
// touch keeps it on). Not while setting up Wi-Fi, linking or uploading a ride.
void autoOff(unsigned long now) {
  static unsigned long lastActive = 0;
  int mins = AUTO_OFF_MIN[autoOffChoice];
  if (!lastActive || mins == 0 || (haveFix && heldMph() >= 2) || pressed || netUploading() ||
      netPortalActive() || netHubState() == HUB_GETTING_CODE || netHubState() == HUB_SHOW_CODE) lastActive = now;
  if ((long)(lastTouchMs - lastActive) > 0) lastActive = lastTouchMs;
  long idle = (long)(now - lastActive);
  long limit = (long)mins * 60000L;
  if (mins == 0 || idle < limit - 30000) return;
  if (idle >= limit) { powerOff("Auto off"); return; }
  char buf[32];
  snprintf(buf, sizeof(buf), "Turning off in %ld s", (limit - idle + 999) / 1000);
  toast(buf, 1200);
}

// Ride recording: starts when you ride, one sample a second, ends after 5 minutes
// stopped (the stop isn't part of the ride) or at 4 hours (then a new ride starts).
void recordRide(unsigned long now) {
  static unsigned long lastSampleMs = 0, stoppedSince = 0, nextTryMs = 0;
  if (!ridesReady()) return;
  if (!rideRecording()) {
    if (riding && haveFix && utcDate[0] && utcHms[0] && now >= nextTryMs) {
      char iso[24];
      snprintf(iso, sizeof(iso), "%sT%.2s:%.2s:%.2sZ", utcDate, utcHms, utcHms + 2, utcHms + 4);
      if (rideStart(iso, netHubState() == HUB_LINKED ? netSelectedBike() : -1, useMph)) {
        lastSampleMs = now - 1000;
        stoppedSince = 0;
      } else {
        nextTryMs = now + 60000;
        toast("Ride memory full", 2500);
      }
    }
    return;
  }
  if (now - lastSampleMs < 1000) return;
  lastSampleMs += 1000;
  if (now - lastSampleMs > 3000) lastSampleMs = now;          // don't catch up after a long pause
  float mps = haveFix ? gpsMph * 0.44704f : 0;
  rideSample(mps, haveFix && !isnan(altSmoothM), altSmoothM);
  if (mps < 0.45f) { if (!stoppedSince) stoppedSince = now; }
  else stoppedSince = 0;
  if (stoppedSince && now - stoppedSince > 5UL * 60UL * 1000UL) { rideStop(); stoppedSince = 0; rideCacheMs = 0; }
  else if (rideSeconds() >= RIDE_MAX_S) { rideStop(); rideCacheMs = 0; }
}

void loop() {
  static unsigned long lastFrame = 0, lastNumber = 0, lastBattery = 0, lastReport = 0;
  static unsigned long frames = 0;
  readGPS();

  unsigned long now = millis();
  if (now - lastFrame < 33) return;
  float dt = (now - lastFrame) / 1000.0f;
  lastFrame = now;

  // Riding = held above 5 mph for 2 s (so GPS jitter indoors doesn't count)
  if (haveFix && heldMph() >= 5) {
    if (!ridingSince) ridingSince = now;
    riding = now - ridingSince >= 2000;
  } else {
    ridingSince = 0;
    riding = false;
  }

  handleTouch(now);
  netSetRiding(riding);

  // Speed, trip max, elevation
  shownMph += (gpsMph - shownMph) * min(1.0f, dt * 8);
  if (haveAltitude) {
    if (isnan(altSmoothM)) altSmoothM = altitudeM;
    altSmoothM += (altitudeM - altSmoothM) * min(1.0f, dt / 3.0f);
    if (haveFix) {
      if (isnan(climbRefM)) climbRefM = altSmoothM;
      if (altSmoothM > climbRefM + 3) { climbM += altSmoothM - climbRefM; climbRefM = altSmoothM; }
      else if (altSmoothM < climbRefM - 3) climbRefM = altSmoothM;
    }
  }
  static unsigned long lastRateMs = 0, lastRmcCount = 0;
  if (now - lastRateMs >= 1000) {
    gpsRateHz = (rmcCount - lastRmcCount) * 1000.0f / (now - lastRateMs);
    lastRmcCount = rmcCount;
    lastRateMs = now;
  }
  if (now - lastNumber >= 250) {
    lastNumber = now;
    numberMph = (int)roundf(shownMph * unitK());
    if (shownMph < 1) numberMph = 0;
    if (haveFix) {
      tripMaxMph = max(tripMaxMph, heldMph());
      if (tripMaxMph > allTimeMaxMph + 1) { allTimeMaxMph = tripMaxMph; }
    }
    if (!isnan(altSmoothM)) {
      altShown = useMph ? (int)(roundf(altSmoothM * 3.28084f / 10) * 10) : (int)(roundf(altSmoothM / 3) * 3);
    }
  }

  // Battery: warn at about 10 %, turn off when empty (below 3.45 V for 10 s)
  if (now - lastBattery >= 2000) {
    lastBattery = now;
    float prevV = batteryV;
    batteryV = readBattery();
    updateBattery(batteryV, prevV, now);
    if (brightness == 0) applyBrightness();   // Auto follows the time of day
    int pct = batteryPct;
    if (pct > 12) lowWarned = false;
    if (pct <= 10 && !lowWarned) { lowWarned = true; toast("Battery low", 2500); }
    if (batteryV < 3.45f) {
      if (!emptySince) emptySince = now;
      if (now - emptySince > 10000) powerOff("Battery empty");
    } else {
      emptySince = 0;
    }
  }

  recordRide(now);
  autoOff(now);
  waitingRides = ridesWaiting();

  // Settings screen: slide between pages, close after 10 s untouched or when moving
  if (settingsOpen) {
    viewX = page * (float)S;
    bool idle = !pressed && (long)(now - lastTouchMs) > 10000 && !pageBusy();
    if (idle || riding) {
      Serial.println(idle ? "Settings closed: 10 s without a touch" : "Settings closed: riding");
      settingsOpen = false;
      saveSettings();
    }
  }

  backgroundsUpToDate();
  if (settingsOpen) drawSettings();
  else if (infoOpen) drawInfo();
  else if (layout == 1) drawDigits();
  else if (layout == 2) drawSpeedTest();
  else drawGauge();
  drawToast();
  pushFrame();
  frames++;

  if (now - lastReport >= 5000) {
    Serial.printf("%.0f frames/s | fix %s | sats %d | %.1f mph | battery %.2f V (%d%%) | touch: %lu with finger, %lu errors of %lu reads\n",
                  frames * 1000.0f / (now - lastReport), haveFix ? "yes" : "no", satellites, gpsMph,
                  batteryV, batteryPct, touchFinger, touchErrors, touchReads);
    touchReads = touchFinger = touchErrors = 0;
    int pf; float pms; int temiss;
    display_stats(&pf, &pms, &temiss);
    Serial.printf("screen: %.1f ms to send a picture, sync signal missed %d of %d times\n", pms, temiss, pf);
    frames = 0;
    lastReport = now;
  }
}
