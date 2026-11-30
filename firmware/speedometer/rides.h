// Ride recording to the board's own flash memory (no SD card).
//
// A ride is two files in the "ffat" partition (about 9.9 MB):
//   /r/<id>.bin  one 8-byte sample per second: time, speed, elevation
//   /r/<id>.txt  a few "key=value" lines: start time, bike, unit, state
// Only speed and elevation are kept, never the position (RuckusHub never stores routes).
// A 1-hour ride is about 30 KB, so the memory holds a few hundred hours.
#pragma once
#include <Arduino.h>

struct RideInfo {
  int id;
  char start[24];      // "2026-11-30T14:02:11Z"
  int bike;            // RuckusHub garage machine id, -1 = no bike
  bool mph;            // unit chosen on the device when it was recorded
  int state;           // 0 recording, 1 waiting to upload, 2 uploaded, 3 refused by RuckusHub
  uint32_t durS;       // seconds from start to the last moving second
  float distM;         // from the speed samples
  float maxMps;
};

enum { RIDE_RECORDING = 0, RIDE_WAITING = 1, RIDE_SENT = 2, RIDE_REFUSED = 3 };

const uint32_t RIDE_MAX_S = 4 * 3600;   // RuckusHub keeps up to 4 hours per ride

bool ridesBegin();                         // mount storage, finish rides cut off by power loss
bool ridesReady();
bool rideRecording();
uint32_t rideSeconds();                    // length of the ride being recorded
bool rideStart(const char *startIso, int bikeId, bool mph);
void rideSample(float mps, bool haveAlt, float altM);   // call once a second while recording
void rideStop();                           // finish (short rides are thrown away)

int ridesList(RideInfo *out, int maxCount);   // newest first, finished rides only
int ridesWaiting();                           // finished, not uploaded yet
bool rideNextWaiting(RideInfo &info);          // oldest one waiting to upload
// Builds RuckusHub's ride JSON in a PSRAM buffer (free() it). Returns nullptr if empty.
char *rideBuildJson(const RideInfo &info, size_t &len);
void rideSetState(int id, int state);
size_t ridesFreeBytes();
