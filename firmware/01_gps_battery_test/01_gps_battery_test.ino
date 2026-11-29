// RuckusHub Speedometer - hardware test 1: GPS and battery
// ---------------------------------------------------------------------------
// Checks the wiring before we put anything on the screen.
// Open Tools > Serial Monitor (115200 baud) to see the results.
//
// Pins (from Waveshare's schematic, see NOTES.md):
//   GPS T (transmit) -> board UART plug RXD = GPIO44
//   GPS R (receive)  <- board UART plug TXD = GPIO43
//   Battery voltage  =  GPIO4 through the board's divider (reading x 3)
// ---------------------------------------------------------------------------

#include <Arduino.h>

#define GPS_RX_PIN 44   // the board receives here (UART plug RXD)
#define GPS_TX_PIN 43   // the board transmits here (UART plug TXD)
#define BAT_ADC_PIN 4   // battery voltage divider (x 3)

HardwareSerial GPS(1);

// The BE-880's spec sheet says 38400, its listing says 115200; older modules use 9600.
const long BAUDS[] = {38400, 115200, 9600};
long gpsBaud = 0;

// Listen for a moment and decide whether real GPS sentences are arriving.
bool tryBaud(long baud) {
  GPS.end();
  GPS.begin(baud, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
  unsigned long start = millis();
  int sentences = 0;
  char prev = 0;
  while (millis() - start < 2500) {
    while (GPS.available()) {
      char c = GPS.read();
      if (prev == '$' && c == 'G') sentences++;   // every GPS sentence starts with "$G"
      prev = c;
    }
  }
  return sentences >= 2;
}

float batteryVolts() {
  return analogReadMilliVolts(BAT_ADC_PIN) * 3 / 1000.0;
}

// Split a sentence like "$GNRMC,123519,A,4807.038,N,..." into its comma fields.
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

// What we've learned from the GPS so far
bool haveFix = false;
int satellites = 0;
float speedMph = 0;
float altitudeM = 0;
bool haveAltitude = false;
unsigned long sentencesSeen = 0;

void handleSentence(const String &line) {
  if (!line.startsWith("$G") || line.length() < 7) return;
  sentencesSeen++;
  String f[20];
  int n = splitFields(line, f, 20);
  String type = line.substring(3, 6);

  if (type == "RMC" && n > 7) {            // recommended minimum: fix status and speed
    haveFix = (f[2] == "A");
    speedMph = f[7].toFloat() * 1.15078;   // knots to mph
  } else if (type == "GGA" && n > 9) {     // fix data: satellites and altitude
    satellites = f[7].toInt();
    if (f[9].length() > 0) {
      altitudeM = f[9].toFloat();
      haveAltitude = true;
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(2000);  // time to open the Serial Monitor
  Serial.println();
  Serial.println("RuckusHub Speedometer - hardware test 1 (GPS + battery)");
  Serial.println("--------------------------------------------------------");

  analogSetPinAttenuation(BAT_ADC_PIN, ADC_11db);
  Serial.printf("Battery: %.2f V\n", batteryVolts());

  for (long baud : BAUDS) {
    Serial.printf("Listening for the GPS at %ld baud... ", baud);
    if (tryBaud(baud)) {
      gpsBaud = baud;
      Serial.println("found it!");
      break;
    }
    Serial.println("nothing");
  }

  if (!gpsBaud) {
    Serial.println();
    Serial.println("No data from the GPS. Check:");
    Serial.println(" - Is the blue TX light on the GPS blinking? If not, it has no power:");
    Serial.println("   GPS V to battery + (header BAT pin or the battery's red wire), G to GND.");
    Serial.println(" - If it blinks: GPS T must go to the UART plug's RXD, and R to TXD.");
    Serial.println("   Swapping those two wires is the most common mistake.");
    Serial.println("Still listening at 38400 in case it starts late...");
    GPS.begin(38400, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
  }
  Serial.println();
}

void loop() {
  static String line;
  static unsigned long lastReport = 0;

  while (GPS.available()) {
    char c = GPS.read();
    if (c == '\n') {
      handleSentence(line);
      line = "";
    } else if (c != '\r' && line.length() < 120) {
      line += c;
    }
  }

  if (millis() - lastReport >= 1000) {
    lastReport = millis();
    if (sentencesSeen == 0) {
      Serial.printf("No GPS data yet | Battery %.2f V\n", batteryVolts());
    } else if (!haveFix) {
      Serial.printf("Searching for satellites (%d in view) | Battery %.2f V\n",
                    satellites, batteryVolts());
    } else {
      Serial.printf("FIX | Satellites %d | Speed %.1f mph | Elevation %s | Battery %.2f V\n",
                    satellites, speedMph,
                    haveAltitude ? (String((int)(altitudeM * 3.28084)) + " ft").c_str() : "--",
                    batteryVolts());
    }
  }
}
