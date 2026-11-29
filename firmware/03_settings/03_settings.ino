// RuckusHub Speedometer - test 3: touch, settings, themes and power
// ---------------------------------------------------------------------------
// Everything from test 2, plus the settings screen from the simulator:
//   - hold the screen 2 s while stopped to open settings
//   - swipe left/right between pages, tap to change, hold the round buttons
//   - pages: Units, Gauge top speed, Trip max, Brightness, Elevation, Theme, Power
//   - settings are kept through power-off (flash)
//   - Power page: hold "Off" 2 s. Press BOOT or plug in USB to turn it back on.
//   - battery low warning; turns itself off when the battery is empty
//
// Needs: ESP32 package 3.3.12, libraries "GFX Library for Arduino" and "U8g2".
// Board settings as in test 2.
// ---------------------------------------------------------------------------

#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include <Arduino_GFX_Library.h>
#include <U8g2lib.h>
#include "esp_sleep.h"
#include "display_bsp.h"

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
  {"White",  0xffffff, 0xe2e4e8, -2, 0x1d1f22, 0x6b6e74, 0x3b3d42, 0x1d1f22, 0x111214, 0x8a8d93, 0x00873c, 0xa85400, 0x00a14a, 0xe07000, 0xd0001c, -1, -1, true},
  {"Teal",   0x02292a, 0x0e9f9b, -1, 0xffffff, 0xb5f2ee, 0xb5f2ee, 0xffffff, 0xffffff, 0xb5f2ee, 0x2fe07a, 0xffb020, 0x2fe07a, 0xffb020, 0xff3b30, -1, -1, false},
  {"Ruckus", 0x28282c, 0x0a0a0b, 0x2c2c31, 0xd8d8d8, 0x6b6e74, 0xa3a3a8, 0xc9cbd0, 0xffffff, 0x4a4d53, 0x2fe07a, 0xffb020, 0x2fe07a, 0xffb020, 0xff3b30, 0xff6a13, 0xff6a13, false},
  {"Night",  0x000000, 0x000000, 0x1c0907, 0xa3372f, 0x4a1714, 0x8a2e27, 0xa3372f, 0xff4a3d, 0x4a1714, 0xc0392b, 0xe0533f, 0x7d241d, 0xb8352a, 0xff3b30, -1, -1, false},
};
const int THEME_COUNT = sizeof(THEMES) / sizeof(THEMES[0]);  // 11
const int THEME_AUTO = THEME_COUNT;                           // the 12th choice
const int THEME_NIGHT = 10;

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
bool showAlt = true;
int themeChoice = 0;           // 0..THEME_COUNT-1 or THEME_AUTO
float allTimeMaxMph = 0;

void loadSettings() {
  prefs.begin("speedo", true);
  useMph = prefs.getBool("mph", true);
  scaleChoice = prefs.getInt("scale", 3);
  brightness = prefs.getInt("bright", 0);
  showAlt = prefs.getBool("alt", true);
  themeChoice = prefs.getInt("theme", 0);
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
  prefs.putInt("theme", themeChoice);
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

void handleSentence(const String &line) {
  if (!line.startsWith("$G") || line.length() < 7) return;
  String f[20];
  int n = splitFields(line, f, 20);
  String type = line.substring(3, 6);
  if (type == "RMC" && n > 7) {
    haveFix = (f[2] == "A");
    if (f[1].length() >= 6) {
      utcHours = f[1].substring(0, 2).toInt() + f[1].substring(2, 4).toInt() / 60.0f;
    }
    if (haveFix) {
      lastFixMs = millis();
      float mph = f[7].toFloat() * 1.15078f;
      gpsMph = mph < 1.0f ? 0 : mph;
      if (f[5].length() > 3) {
        float raw = f[5].toFloat();                 // dddmm.mmmm
        int deg = (int)(raw / 100);
        longitude = deg + (raw - deg * 100) / 60.0f;
        if (f[6] == "W") longitude = -longitude;
      }
    } else {
      gpsMph = 0;
    }
    recentMph[recentIdx] = gpsMph;
    recentIdx = (recentIdx + 1) % 5;
  } else if (type == "GGA" && n > 9) {
    satellites = f[7].toInt();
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

bool isNightNow() {
  if (utcHours < 0) return false;
  float solar = fmodf(utcHours + longitude / 15.0f + 48.0f, 24.0f);  // rough local sun time
  return solar < 6.5f || solar > 18.5f;
}

// =====================================================================
// Battery and power
// =====================================================================
float readBattery() {
  uint32_t sum = 0;
  for (int i = 0; i < 8; i++) sum += analogReadMilliVolts(BAT_ADC_PIN);
  return sum / 8.0f * 3.0f / 1000.0f;
}
int batteryPercent(float v) {
  const float V[] = {3.30, 3.60, 3.70, 3.75, 3.80, 3.90, 4.00, 4.10, 4.20};
  const float P[] = {0, 5, 20, 35, 50, 65, 80, 92, 100};
  if (v <= V[0]) return 0;
  for (int i = 1; i < 9; i++)
    if (v <= V[i]) return (int)(P[i - 1] + (P[i] - P[i - 1]) * (v - V[i - 1]) / (V[i] - V[i - 1]));
  return 100;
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

int textWidth(const char *s, const uint8_t *font) {
  gfx->setFont(font);
  int16_t x1, y1;
  uint16_t w, h;
  gfx->getTextBounds(s, 0, 100, &x1, &y1, &w, &h);
  return w;
}
void centerText(const char *s, int x, int y, const uint8_t *font, uint16_t c) {
  gfx->setFont(font);
  int16_t x1, y1;
  uint16_t w, h;
  gfx->getTextBounds(s, 0, y, &x1, &y1, &w, &h);
  gfx->setTextColor(c);
  gfx->setCursor(x - (int)w / 2 - x1, y);
  gfx->print(s);
}
void leftText(const char *s, int x, int y, const uint8_t *font, uint16_t c) {
  gfx->setFont(font);
  gfx->setTextColor(c);
  gfx->setCursor(x, y);
  gfx->print(s);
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
  arc(ARC_OUT, ARC_IN, ARC_START, ARC_START + SWEEP, col.track);
  int step = 10, lab = maxv <= 60 ? 10 : maxv <= 100 ? 20 : 40;
  if (maxv > 100) step = 20;
  char buf[8];
  for (int s = 0; s <= maxv; s += step) {
    float a = radians(ARC_START + SWEEP * s / (float)maxv);
    bool big = (s % lab == 0);
    float rA = ARC_IN - 8, rB = ARC_IN - (big ? 24 : 16);
    thickLine(C + cosf(a) * rA, C + sinf(a) * rA, C + cosf(a) * rB, C + sinf(a) * rB, big ? 3 : 2, big ? col.tickMaj : col.tickMin);
    if (big) {
      snprintf(buf, sizeof(buf), "%d", s);
      centerText(buf, C + cosf(a) * (ARC_IN - 46), C + sinf(a) * (ARC_IN - 46) + 8, u8g2_font_helvB18_tr, col.label);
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
const int PAGES = 7;  // Units, Gauge, Trip max, Brightness, Elevation, Theme, Power
bool settingsOpen = false;
int page = 0;
float viewX = 0, dragX = 0;
unsigned long lastTouchMs = 0;

// Touch gesture state
bool pressed = false, used = false;
int holdKind = 0;                  // 0 none, 1 open settings, 2 round button on a page
int startX = 0, startY = 0, lastX = 0;
unsigned long pressMs = 0;
const int BTN_Y = C + 128;

bool pageHasButton(int p) { return p == 2 || p == 6; }
float pageHoldSecs(int p) { return p == 6 ? 2.0f : 1.5f; }

void powerOff(const char *why);

void pageTap(int p) {
  switch (p) {
    case 0: useMph = !useMph; break;
    case 1: scaleChoice = (scaleChoice + 1) % (SCALE_COUNT + 1); break;
    case 3: brightness = (brightness + 1) % 4; display_brightness(BRIGHT_LEVEL[brightness]); break;
    case 4: showAlt = !showAlt; break;
    case 5: themeChoice = (themeChoice + 1) % (THEME_COUNT + 1); break;
    default: return;
  }
  saveSettings();
}
void pageHoldDone(int p) {
  if (p == 2) { tripMaxMph = 0; toast("Trip max reset"); }
  if (p == 6) powerOff("Turning off...");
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
    if (!settingsOpen) {
      if (riding) toast("Stop to open settings");
      else holdKind = 1;
    } else if (pageHasButton(page) && abs(x - C) < 56 && abs(y - BTN_Y) < 56) {
      holdKind = 2;
    }
  } else if (down && pressed) {                             // finger moving
    lastX = x; lastTouchMs = now;
    if (abs(x - startX) > 20 || abs(y - startY) > 20) holdKind = 0;
    if (settingsOpen && !used) dragX = x - startX;
    if (holdKind == 1 && riding) { holdKind = 0; toast("Stop to open settings"); }
    if (holdKind == 1 && now - pressMs >= 2000) {
      settingsOpen = true; page = 0; viewX = 0; dragX = 0; holdKind = 0; used = true;
    }
    if (holdKind == 2 && now - pressMs >= pageHoldSecs(page) * 1000) {
      holdKind = 0; used = true;
      pageHoldDone(page);
    }
  } else if (!down && pressed) {                            // finger up
    pressed = false; lastTouchMs = now;
    if (settingsOpen && !used) {
      int dx = lastX - startX;
      // Swipe pages; they wrap around (Units <-> Power). When wrapping, start the
      // slide from just beyond the end so it still moves the way the finger did.
      if (dx < -60) {
        if (page < PAGES - 1) page++;
        else { page = 0; viewX = -S - dx; }
      } else if (dx > 60) {
        if (page > 0) page--;
        else { page = PAGES - 1; viewX = PAGES * (float)S - dx; }
      }
      else if (abs(dx) < 12 && now - pressMs < 500) pageTap(page);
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
  arc(r + w / 2, r - w / 2, -90, -90 + 360 * min(frac, 1.0f), c);
}

void drawBattery(int cx, int y) {
  int pct = batteryPercent(batteryV);
  uint16_t c = pct <= 10 ? col.z2 : pct <= 20 ? col.warn : col.sub;
  char buf[8];
  snprintf(buf, sizeof(buf), "%d%%", pct);
  int tw = textWidth(buf, u8g2_font_helvB18_tr);
  int x0 = cx - (38 + tw) / 2;
  gfx->drawRect(x0, y - 14, 28, 14, c);
  gfx->drawRect(x0 + 1, y - 13, 26, 12, c);
  gfx->fillRect(x0 + 28, y - 10, 3, 6, c);
  gfx->fillRect(x0 + 3, y - 11, max(1, 22 * pct / 100), 8, c);
  leftText(buf, x0 + 38, y, u8g2_font_helvB18_tr, c);
}

void drawGauge() {
  memcpy(gfx->getFramebuffer(), bgGauge, FRAME_BYTES);
  const bool ok = haveFix;
  const float k = unitK();
  const int maxv = builtMax;
  char buf[24];

  float frac = constrain(shownMph * k / maxv, 0.0f, 1.0f);
  uint16_t zc = frac < 0.6f ? col.z0 : frac < 0.85f ? col.z1 : col.z2;
  if (ok && frac > 0.003f) arc(ARC_OUT, ARC_IN, ARC_START, ARC_START + SWEEP * frac, zc);
  if (tripMaxMph > 0) {
    float a = radians(ARC_START + SWEEP * min(1.0f, tripMaxMph * k / maxv));
    thickLine(C + cosf(a) * (ARC_OUT + 2), C + sinf(a) * (ARC_OUT + 2), C + cosf(a) * (ARC_IN - 6), C + sinf(a) * (ARC_IN - 6), 3, col.num);
  }

  gfx->fillCircle(C - 46, 112, 6, ok ? col.ok : col.warn);
  snprintf(buf, sizeof(buf), "%d sats", satellites);
  leftText(buf, C - 34, 120, u8g2_font_helvB18_tr, col.sub);
  drawBattery(C, 152);

  if (ok) {
    snprintf(buf, sizeof(buf), "%d", numberMph);
    centerText(buf, C, C + 58, u8g2_font_logisoso92_tn, col.num);
    centerText(useMph ? "MPH" : "KM/H", C, C + 104, u8g2_font_helvB24_tr, col.unit);
  } else {
    centerText("--", C, C + 50, u8g2_font_logisoso92_tn, col.dim);
    centerText("Searching for satellites", C, C + 104, u8g2_font_helvB18_tr, col.warn);
  }

  snprintf(buf, sizeof(buf), "MAX %d", (int)roundf(tripMaxMph * k));
  centerText(buf, C, C + 160, u8g2_font_helvB24_tr, col.sub);

  if (showAlt) {
    if (ok && !isnan(altSmoothM)) snprintf(buf, sizeof(buf), "%d %s", altShown, useMph ? "FT" : "M");
    else snprintf(buf, sizeof(buf), "-- %s", useMph ? "FT" : "M");
    int w = textWidth(buf, u8g2_font_helvB18_tr);
    int x0 = C - (w + 26) / 2, yb = C + 196;
    gfx->fillTriangle(x0, yb, x0 + 9, yb - 16, x0 + 18, yb, col.label);
    gfx->fillTriangle(x0 + 10, yb, x0 + 16, yb - 11, x0 + 22, yb, col.label);
    leftText(buf, x0 + 26, yb, u8g2_font_helvB18_tr, col.label);
  }

  // "Hold for settings" ring while the finger is down
  if (pressed && holdKind == 1) {
    float f = min(1.0f, (millis() - pressMs) / 2000.0f);
    gfx->fillCircle(C, C, 190, col.light ? C565(0xffffff) : C565(0x000000));
    ring(150, 1, col.track, 10);
    ring(150, f, col.num, 10);
    centerText("Hold for settings", C, C + 10, u8g2_font_helvB24_tr, col.num);
  }
}

void pageText(int p, char *val, char *sub, char *hint) {
  sub[0] = 0;
  strcpy(hint, "Tap to change");
  switch (p) {
    case 0: strcpy(val, useMph ? "MPH" : "KM/H"); strcpy(hint, "Tap to switch"); break;
    case 1:
      if (scaleChoice == SCALE_AUTO) { strcpy(val, "AUTO"); sprintf(sub, "Now 0-%d", gaugeMax()); }
      else sprintf(val, "%d", SCALES[scaleChoice]);
      break;
    case 2: sprintf(val, "%d", (int)roundf(tripMaxMph * unitK())); strcpy(sub, useMph ? "MPH" : "KM/H"); strcpy(hint, "Hold to reset"); break;
    case 3: strcpy(val, BRIGHT_NAMES[brightness]); break;
    case 4: strcpy(val, showAlt ? "SHOW" : "HIDE"); strcpy(sub, useMph ? "In feet" : "In metres"); break;
    case 5:
      if (themeChoice == THEME_AUTO) { strcpy(val, "AUTO"); sprintf(sub, "Now: %s", THEMES[activeTheme()].name); }
      else { strcpy(val, THEMES[themeChoice].name); for (char *q = val; *q; q++) *q = toupper(*q); }
      break;
    case 6: sprintf(val, "%d%%", batteryPercent(batteryV)); sprintf(sub, "Battery %.2f V", batteryV); strcpy(hint, "Hold 2 s to turn off"); break;
  }
}

const char *PAGE_NAMES[] = {"Units", "Gauge top speed", "Trip max", "Brightness", "Elevation", "Theme", "Power"};

void drawSettings() {
  memcpy(gfx->getFramebuffer(), bgPlain, FRAME_BYTES);
  char val[24], sub[32], hint[32];
  for (int p = 0; p < PAGES; p++) {
    int ox = (int)(p * S - viewX);
    if (abs(ox) >= S) continue;
    pageText(p, val, sub, hint);
    centerText(PAGE_NAMES[p], C + ox, 140, u8g2_font_helvB24_tr, col.label);
    bool btn = pageHasButton(p);
    int vy = btn ? C + 18 : C + 38;
    int len = strlen(val);
    const uint8_t *vf = len > 6 ? u8g2_font_logisoso38_tr : len > 4 ? u8g2_font_logisoso46_tr : u8g2_font_logisoso58_tr;
    centerText(val, C + ox, vy, vf, col.num);
    if (sub[0]) centerText(sub, C + ox, vy + 40, u8g2_font_helvB18_tr, col.label);
    if (btn) {
      float held = (pressed && holdKind == 2 && p == page) ? min(1.0f, (millis() - pressMs) / (pageHoldSecs(p) * 1000.0f)) : 0;
      gfx->fillCircle(C + ox, BTN_Y, 44, col.track);
      gfx->drawCircle(C + ox, BTN_Y, 44, col.dim);
      if (held > 0) {
        // progress ring around the button
        float a0 = -90, a1 = -90 + 360 * held;
        for (float a = a0; a < a1; a += 2) {
          float r = radians(a);
          gfx->fillCircle(C + ox + cosf(r) * 44, BTN_Y + sinf(r) * 44, 3, col.z2);
        }
      }
      centerText(p == 6 ? "Off" : "Reset", C + ox, BTN_Y + 9, u8g2_font_helvB24_tr, col.num);
      centerText(hint, C + ox, BTN_Y + 72, u8g2_font_helvB18_tr, col.label);
    } else {
      centerText(hint, C + ox, C + 128, u8g2_font_helvB24_tr, col.warn);
    }
  }
  for (int i = 0; i < PAGES; i++) {
    int cx = C + (i - (PAGES - 1) / 2.0f) * 20;
    gfx->fillCircle(cx, 88, i == page ? 6 : 5, i == page ? col.num : col.dim);
  }
  long idleSigned = (long)(millis() - lastTouchMs);
  unsigned long idle = idleSigned > 0 ? (unsigned long)idleSigned : 0;
  if (!pressed && idle > 7000) {
    char buf[20];
    snprintf(buf, sizeof(buf), "Closing in %lu", (10000 - min(idle, 10000UL) + 999) / 1000);
    centerText(buf, C, S - 34, u8g2_font_helvB18_tr, col.dim);
  }
}

void drawToast() {
  if (millis() >= toastUntil) return;
  int w = 300, h = 50, x = C - w / 2, y = S - 118;
  gfx->fillRoundRect(x, y, w, h, 25, col.panel);
  centerText(toastText.c_str(), C, y + 34, u8g2_font_helvB24_tr, col.num);
}

void pushFrame() { display_push(gfx->getFramebuffer()); }

void showMessage(const char *big, const char *small) {
  memcpy(gfx->getFramebuffer(), bgPlain, FRAME_BYTES);
  centerText(big, C, C - 4, u8g2_font_helvB24_tr, col.num);
  if (small) centerText(small, C, C + 34, u8g2_font_helvB18_tr, col.label);
  pushFrame();
}

void powerOff(const char *why) {
  settingsOpen = false;
  if (allTimeMaxMph < tripMaxMph) allTimeMaxMph = tripMaxMph;
  saveSettings();
  showMessage(why, "Saving trip");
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
  Serial.println("\nRuckusHub Speedometer - test 3 (settings)");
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
  gfx->setRotation(SCREEN_ROTATION);
  gfx->setUTF8Print(true);
  display_brightness(BRIGHT_LEVEL[brightness]);

  buildBackgrounds();
  memcpy(gfx->getFramebuffer(), bgPlain, FRAME_BYTES);
  centerText("RuckusHub", C, C - 52, u8g2_font_helvB24_tr, C565(0xff6a13));
  centerText("GPS", C, C + 8, u8g2_font_logisoso42_tr, col.ok);
  centerText("Speedometer", C, C + 48, u8g2_font_helvB24_tr, col.label);
  pushFrame();

  Wire.begin(TOUCH_SDA, TOUCH_SCL, 300000);  // same speed as Waveshare's driver
  Wire.beginTransmission(TOUCH_ADDR);   // touch controller to normal mode
  Wire.write(0x00);
  Wire.write(0x00);
  Wire.endTransmission();

  batteryV = readBattery();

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
  lastTouchMs = millis();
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

  // Speed, trip max, elevation
  shownMph += (gpsMph - shownMph) * min(1.0f, dt * 8);
  if (haveAltitude) {
    if (isnan(altSmoothM)) altSmoothM = altitudeM;
    altSmoothM += (altitudeM - altSmoothM) * min(1.0f, dt / 3.0f);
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
    batteryV = readBattery();
    int pct = batteryPercent(batteryV);
    if (pct > 12) lowWarned = false;
    if (pct <= 10 && !lowWarned) { lowWarned = true; toast("Battery low", 2500); }
    if (batteryV < 3.45f) {
      if (!emptySince) emptySince = now;
      if (now - emptySince > 10000) powerOff("Battery empty");
    } else {
      emptySince = 0;
    }
  }

  // Settings screen: slide between pages, close after 10 s untouched or when moving
  if (settingsOpen) {
    float target = page * (float)S - dragX;
    viewX += (target - viewX) * (pressed ? 1.0f : min(1.0f, dt * 14));
    bool idle = !pressed && (long)(now - lastTouchMs) > 10000;
    if (idle || riding) {
      Serial.println(idle ? "Settings closed: 10 s without a touch" : "Settings closed: riding");
      settingsOpen = false;
      saveSettings();
    }
  }

  backgroundsUpToDate();
  if (settingsOpen) drawSettings();
  else drawGauge();
  drawToast();
  pushFrame();
  frames++;

  if (now - lastReport >= 5000) {
    Serial.printf("%.0f frames/s | fix %s | sats %d | %.1f mph | battery %.2f V (%d%%) | touch: %lu with finger, %lu errors of %lu reads\n",
                  frames * 1000.0f / (now - lastReport), haveFix ? "yes" : "no", satellites, gpsMph,
                  batteryV, batteryPercent(batteryV), touchFinger, touchErrors, touchReads);
    touchReads = touchFinger = touchErrors = 0;
    frames = 0;
    lastReport = now;
  }
}
