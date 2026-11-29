// RuckusHub Speedometer - test 2: the speedometer on the real screen
// ---------------------------------------------------------------------------
// Draws the approved gauge (simulator.html, Black theme) from live GPS data:
// arc + big speed number, satellites, battery, trip max and elevation.
// Not yet: settings, themes, touch, recording, sleep. Those come next.
//
// Needs (Arduino IDE):
//   - Board package "esp32 by Espressif Systems" version 3.3.12
//     (the version Waveshare tests this board with)
//   - Library "GFX Library for Arduino" (by Moon On Our Nation)
//   - Library "U8g2" (by oliver)
// Board settings: ESP32S3 Dev Module, USB CDC On Boot Enabled, Flash 16MB,
//   PSRAM OPI PSRAM, Partition "16M Flash (3MB APP/9.9MB FATFS)".
// ---------------------------------------------------------------------------

#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <U8g2lib.h>
#include "display_bsp.h"

// 1 = upright with USB-C at the bottom (as in the case). If it's upside down on your
// board, use 3. Each step of 1 turns the picture a quarter turn.
#define SCREEN_ROTATION 1

#define GPS_RX_PIN 44     // UART plug RXD  <- GPS T
#define GPS_TX_PIN 43     // UART plug TXD  -> GPS R
#define BAT_ADC_PIN 4     // battery divider, reading x 3
#define USE_MPH true      // false = km/h
#define GAUGE_MAX 100     // top of the dial
#define GPS_10HZ true     // ask the GPS for 10 updates a second

// ---------- colours (Black theme from the simulator) ----------
static inline uint16_t C565(uint32_t rgb) {
  return ((rgb >> 8) & 0xF800) | ((rgb >> 5) & 0x07E0) | ((rgb >> 3) & 0x001F);
}
const uint16_t COL_BG = C565(0x000000);
const uint16_t COL_TRACK = C565(0x1d1f22);
const uint16_t COL_TICK_MAJ = C565(0xd8d8d8);
const uint16_t COL_TICK_MIN = C565(0x6b6e74);
const uint16_t COL_LABEL = C565(0x9b9ea5);
const uint16_t COL_SUB = C565(0xc9cbd0);
const uint16_t COL_NUM = C565(0xffffff);
const uint16_t COL_DIM = C565(0x4a4d53);
const uint16_t COL_OK = C565(0x2fe07a);
const uint16_t COL_WARN = C565(0xffb020);
const uint16_t COL_RED = C565(0xff3b30);

// ---------- screen ----------
const int S = DISPLAY_W;  // 466
const int C = S / 2;      // centre
Arduino_Canvas *gfx = nullptr;

// ---------- GPS ----------
HardwareSerial GPS(1);
long gpsBaud = 0;
bool haveFix = false;
int satellites = 0;
float gpsMph = 0;        // latest speed from the GPS
float altitudeM = 0;
bool haveAltitude = false;
unsigned long lastFixMs = 0;
unsigned long rmcCount = 0;

// ---------- what the screen shows ----------
float shownMph = 0;      // eases toward gpsMph every frame (the arc)
int numberMph = 0;       // updated 4 times a second (the big number)
float tripMaxMph = 0;
float recentMph[5] = {0, 0, 0, 0, 0};  // last half second of GPS speeds (10 a second)
int recentIdx = 0;
float altSmoothM = NAN;  // about 3 s smoothing
int altShownFt = 0;
float batteryV = 0;

// =====================================================================
// GPS
// =====================================================================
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

// u-blox M10 configuration message (UBX-CFG-VALSET, RAM only: forgotten at power-off)
void ubxValset(const uint8_t *keyvals, uint16_t len) {
  uint8_t msg[8 + 4 + 64];
  uint16_t payloadLen = 4 + len;
  int i = 0;
  msg[i++] = 0xB5; msg[i++] = 0x62;               // sync
  msg[i++] = 0x06; msg[i++] = 0x8A;               // CFG-VALSET
  msg[i++] = payloadLen & 0xFF; msg[i++] = payloadLen >> 8;
  msg[i++] = 0x00; msg[i++] = 0x01;               // version 0, layer = RAM
  msg[i++] = 0x00; msg[i++] = 0x00;               // reserved
  memcpy(msg + i, keyvals, len); i += len;
  uint8_t a = 0, b = 0;
  for (int k = 2; k < i; k++) { a += msg[k]; b += a; }
  msg[i++] = a; msg[i++] = b;
  GPS.write(msg, i);
  GPS.flush();
}

void gpsSetup10Hz() {
  // Turn off the sentences we don't use (GLL, GSA, GSV, VTG), keep RMC + GGA,
  // then measure every 100 ms.
  const uint8_t kv[] = {
    0xCA, 0x00, 0x91, 0x20, 0x00,  // CFG-MSGOUT-NMEA_ID_GLL_UART1 = 0
    0xC0, 0x00, 0x91, 0x20, 0x00,  // CFG-MSGOUT-NMEA_ID_GSA_UART1 = 0
    0xC5, 0x00, 0x91, 0x20, 0x00,  // CFG-MSGOUT-NMEA_ID_GSV_UART1 = 0
    0xB1, 0x00, 0x91, 0x20, 0x00,  // CFG-MSGOUT-NMEA_ID_VTG_UART1 = 0
    0x01, 0x00, 0x21, 0x30, 100, 0 // CFG-RATE-MEAS = 100 ms
  };
  ubxValset(kv, sizeof(kv));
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

void handleSentence(const String &line) {
  if (!line.startsWith("$G") || line.length() < 7) return;
  String f[20];
  int n = splitFields(line, f, 20);
  String type = line.substring(3, 6);
  if (type == "RMC" && n > 7) {
    rmcCount++;
    haveFix = (f[2] == "A");
    if (haveFix) {
      lastFixMs = millis();
      float mph = f[7].toFloat() * 1.15078;
      gpsMph = mph < 1.0 ? 0 : mph;  // GPS wobbles below 1 mph when standing still
      recentMph[recentIdx] = gpsMph;
      recentIdx = (recentIdx + 1) % 5;
    } else {
      gpsMph = 0;
    }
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
  if (haveFix && millis() - lastFixMs > 3000) haveFix = false;  // signal lost
}

// =====================================================================
// Battery
// =====================================================================
float readBattery() {
  uint32_t sum = 0;
  for (int i = 0; i < 8; i++) sum += analogReadMilliVolts(BAT_ADC_PIN);
  return sum / 8.0f * 3.0f / 1000.0f;
}

int batteryPercent(float v) {
  // Rough LiPo curve (resting voltage to %).
  const float V[] = {3.30, 3.60, 3.70, 3.75, 3.80, 3.90, 4.00, 4.10, 4.20};
  const float P[] = {0, 5, 20, 35, 50, 65, 80, 92, 100};
  if (v <= V[0]) return 0;
  for (int i = 1; i < 9; i++) {
    if (v <= V[i]) return (int)(P[i - 1] + (P[i] - P[i - 1]) * (v - V[i - 1]) / (V[i] - V[i - 1]));
  }
  return 100;
}

// =====================================================================
// Drawing helpers
// =====================================================================
const float ARC_START = 135, SWEEP = 270;  // dial starts bottom-left and turns clockwise
const int ARC_OUT = 226, ARC_IN = 200;    // arc outer / inner radius

void arc(int rOut, int rIn, float a, float b, uint16_t col) {
  if (b - a < 0.3f) return;
  if (b > 360.0f) {                       // split where it passes 3 o'clock
    if (a < 360.0f) gfx->fillArc(C, C, rOut, rIn, a, 360.0f, col);
    float a2 = max(0.0f, a - 360.0f), b2 = b - 360.0f;
    if (b2 - a2 >= 0.3f) gfx->fillArc(C, C, rOut, rIn, a2, b2, col);
    return;
  }
  gfx->fillArc(C, C, rOut, rIn, a, b, col);
}

void thickLine(float x0, float y0, float x1, float y1, float w, uint16_t col) {
  float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
  if (len < 0.01f) return;
  float nx = -dy / len * w / 2, ny = dx / len * w / 2;
  gfx->fillTriangle(x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, col);
  gfx->fillTriangle(x0 + nx, y0 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny, col);
}

// Text with its middle at x, baseline at y.
void centerText(const char *s, int x, int y, const uint8_t *font, uint16_t col) {
  gfx->setFont(font);
  int16_t x1, y1;
  uint16_t w, h;
  gfx->getTextBounds(s, 0, y, &x1, &y1, &w, &h);
  gfx->setTextColor(col);
  gfx->setCursor(x - (int)w / 2 - x1, y);
  gfx->print(s);
}

void leftText(const char *s, int x, int y, const uint8_t *font, uint16_t col) {
  gfx->setFont(font);
  gfx->setTextColor(col);
  gfx->setCursor(x, y);
  gfx->print(s);
}

uint16_t zoneColour(float frac) {
  if (frac < 0.6f) return COL_OK;
  if (frac < 0.85f) return COL_WARN;
  return COL_RED;
}

// =====================================================================
// The screen
// =====================================================================
void drawScreen() {
  gfx->fillScreen(COL_BG);
  const bool ok = haveFix;
  const float maxv = GAUGE_MAX;

  // Arc: dark track, then the coloured part up to the current speed
  arc(ARC_OUT, ARC_IN, ARC_START, ARC_START + SWEEP, COL_TRACK);
  float frac = constrain(shownMph / maxv, 0.0f, 1.0f);
  if (ok && frac > 0.003f) arc(ARC_OUT, ARC_IN, ARC_START, ARC_START + SWEEP * frac, zoneColour(frac));

  // Trip max marker
  if (tripMaxMph > 0) {
    float a = radians(ARC_START + SWEEP * min(1.0f, tripMaxMph / maxv));
    thickLine(C + cosf(a) * (ARC_OUT + 2), C + sinf(a) * (ARC_OUT + 2), C + cosf(a) * (ARC_IN - 6), C + sinf(a) * (ARC_IN - 6), 3, COL_NUM);
  }

  // Ticks every 10, labels every 20
  char buf[24];
  for (int s = 0; s <= GAUGE_MAX; s += 10) {
    float a = radians(ARC_START + SWEEP * s / maxv);
    bool big = (s % 20 == 0);
    float rA = ARC_IN - 8, rB = ARC_IN - (big ? 24 : 16);
    thickLine(C + cosf(a) * rA, C + sinf(a) * rA, C + cosf(a) * rB, C + sinf(a) * rB, big ? 3 : 2, big ? COL_TICK_MAJ : COL_TICK_MIN);
    if (big) {
      snprintf(buf, sizeof(buf), "%d", s);
      centerText(buf, C + cosf(a) * (ARC_IN - 46), C + sinf(a) * (ARC_IN - 46) + 8, u8g2_font_helvB18_tr, COL_LABEL);
    }
  }

  // Satellites (dot + count)
  gfx->fillCircle(C - 46, 112, 6, ok ? COL_OK : COL_WARN);
  snprintf(buf, sizeof(buf), "%d sats", satellites);
  leftText(buf, C - 34, 120, u8g2_font_helvB18_tr, COL_SUB);

  // Battery (icon + %)
  {
    int pct = batteryPercent(batteryV);
    uint16_t col = pct <= 10 ? COL_RED : pct <= 20 ? COL_WARN : COL_SUB;
    snprintf(buf, sizeof(buf), "%d%%", pct);
    int x0 = C - 36, y = 152;
    gfx->drawRect(x0, y - 14, 28, 14, col);
    gfx->drawRect(x0 + 1, y - 13, 26, 12, col);
    gfx->fillRect(x0 + 28, y - 10, 3, 6, col);
    gfx->fillRect(x0 + 3, y - 11, max(1, 22 * pct / 100), 8, col);
    leftText(buf, x0 + 38, y, u8g2_font_helvB18_tr, col);
  }

  // Big speed number, unit, or "searching"
  if (ok) {
    snprintf(buf, sizeof(buf), "%d", numberMph);
    centerText(buf, C, C + 58, u8g2_font_logisoso92_tn, COL_NUM);
    centerText(USE_MPH ? "MPH" : "KM/H", C, C + 104, u8g2_font_helvB24_tr, COL_LABEL);
  } else {
    centerText("--", C, C + 50, u8g2_font_logisoso92_tn, COL_DIM);
    centerText("Searching for satellites", C, C + 104, u8g2_font_helvB18_tr, COL_WARN);
  }

  // Trip max
  snprintf(buf, sizeof(buf), "MAX %d", (int)roundf(tripMaxMph));
  centerText(buf, C, C + 160, u8g2_font_helvB24_tr, COL_SUB);

  // Elevation with a small mountain
  if (ok && !isnan(altSmoothM)) snprintf(buf, sizeof(buf), "%d FT", altShownFt);
  else snprintf(buf, sizeof(buf), "-- FT");
  {
    gfx->setFont(u8g2_font_helvB18_tr);
    int16_t x1, y1; uint16_t w, h;
    gfx->getTextBounds(buf, 0, 0, &x1, &y1, &w, &h);
    int x0 = C - ((int)w + 26) / 2, yb = C + 196;
    gfx->fillTriangle(x0, yb, x0 + 9, yb - 16, x0 + 18, yb, COL_LABEL);
    gfx->fillTriangle(x0 + 10, yb, x0 + 16, yb - 11, x0 + 22, yb, COL_LABEL);
    leftText(buf, x0 + 26, yb, u8g2_font_helvB18_tr, COL_LABEL);
  }
}

// =====================================================================
// Setup and loop
// =====================================================================
void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println("\nRuckusHub Speedometer - test 2 (screen)");

  uint8_t id = display_init();
  Serial.printf("Screen chip: %s (id 0x%02x)\n", id == DISPLAY_ID_SH8601 ? "SH8601" : "CO5300", id);

  gfx = new Arduino_Canvas(S, S, nullptr);
  if (!gfx->begin(GFX_SKIP_OUTPUT_BEGIN) || !gfx->getFramebuffer()) {
    Serial.println("Could not make the screen buffer. Is PSRAM set to OPI PSRAM in the Tools menu?");
    while (true) delay(1000);
  }
  gfx->setRotation(SCREEN_ROTATION);
  gfx->setUTF8Print(true);

  // Start-up screen while we look for the GPS
  gfx->fillScreen(COL_BG);
  centerText("GPS", C, C - 6, u8g2_font_logisoso42_tr, COL_OK);
  centerText("Speedometer", C, C + 34, u8g2_font_helvB24_tr, COL_LABEL);
  display_push(gfx->getFramebuffer());

  batteryV = readBattery();
  GPS.setRxBufferSize(2048);
  const long bauds[] = {38400, 115200, 9600};
  for (long b : bauds) {
    if (tryBaud(b)) { gpsBaud = b; break; }
  }
  if (gpsBaud) {
    Serial.printf("GPS found at %ld baud\n", gpsBaud);
    if (GPS_10HZ) {
      gpsSetup10Hz();
      Serial.println("Asked the GPS for 10 updates a second");
    }
  } else {
    Serial.println("No GPS data: check the wiring (see test 1)");
    GPS.begin(38400, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
  }
}

void loop() {
  static unsigned long lastFrame = 0, lastNumber = 0, lastBattery = 0, lastReport = 0;
  static unsigned long frames = 0, lastRmc = 0;
  readGPS();

  unsigned long now = millis();
  if (now - lastFrame >= 33) {               // about 30 frames a second
    float dt = (now - lastFrame) / 1000.0f;
    lastFrame = now;

    shownMph += (gpsMph - shownMph) * min(1.0f, dt * 8);    // arc eases toward the GPS
    if (haveAltitude) {
      if (isnan(altSmoothM)) altSmoothM = altitudeM;
      altSmoothM += (altitudeM - altSmoothM) * min(1.0f, dt / 3.0f);  // about 3 s
    }
    if (now - lastNumber >= 250) {           // big number: 4 times a second
      lastNumber = now;
      numberMph = shownMph < 1 ? 0 : (int)roundf(shownMph);
      if (haveFix) {
        // Trip max only counts a speed held for the last half second, so a brief
        // GPS jump while standing still can't set it.
        float held = recentMph[0];
        for (int i = 1; i < 5; i++) held = min(held, recentMph[i]);
        tripMaxMph = max(tripMaxMph, held);
      }
      if (!isnan(altSmoothM)) altShownFt = (int)(roundf(altSmoothM * 3.28084f / 10) * 10);
    }
    if (now - lastBattery >= 2000) {
      lastBattery = now;
      batteryV = readBattery();
    }

    drawScreen();
    display_push(gfx->getFramebuffer());
    frames++;
  }

  if (now - lastReport >= 5000) {            // a line in the Serial Monitor every 5 s
    float fps = frames * 1000.0f / (now - lastReport);
    float hz = (rmcCount - lastRmc) * 1000.0f / (now - lastReport);
    Serial.printf("%.0f frames/s | GPS %.1f updates/s | fix %s | sats %d | %.1f mph | battery %.2f V\n",
                  fps, hz, haveFix ? "yes" : "no", satellites, gpsMph, batteryV);
    frames = 0;
    lastRmc = rmcCount;
    lastReport = now;
  }
}
