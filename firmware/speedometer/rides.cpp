// Ride recording to flash. See rides.h.
#include "rides.h"
#include <FFat.h>
#include <Preferences.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

struct Sample {
  uint16_t t;       // seconds since the start
  uint16_t cms;     // speed, cm/s
  int16_t alt2;     // elevation in half metres, INT16_MIN = unknown
  uint16_t spare;
};

static bool ready = false;
static SemaphoreHandle_t lock = nullptr;
static File cur;
static RideInfo curInfo;
static bool recording = false;
static uint32_t curT = 0, lastMovingT = 0, lastFlushT = 0;
static float curDist = 0, curMax = 0, movingDist = 0;
static volatile int waitingCount = 0;   // kept up to date, so checking it is free

static const float MOVING_MPS = 0.45f;        // 1 mph
static const uint32_t MIN_RIDE_S = 60;        // shorter rides are thrown away
static const float MIN_RIDE_M = 300;
static const size_t KEEP_FREE = 300 * 1024;   // room kept free; oldest uploaded rides go first
static const int KEEP_SENT = 30;              // uploaded rides kept on the device

struct Lock {
  Lock() { if (lock) xSemaphoreTake(lock, portMAX_DELAY); }
  ~Lock() { if (lock) xSemaphoreGive(lock); }
};

static void binPath(int id, char *p) { sprintf(p, "/r/%d.bin", id); }
static void txtPath(int id, char *p) { sprintf(p, "/r/%d.txt", id); }

static void writeMeta(const RideInfo &r) {
  char p[24];
  txtPath(r.id, p);
  File f = FFat.open(p, FILE_WRITE);
  if (!f) return;
  f.printf("start=%s\nbike=%d\nunit=%s\nstate=%d\ndur=%lu\ndist=%.1f\nmax=%.2f\n", r.start, r.bike,
           r.mph ? "mph" : "kph", r.state, (unsigned long)r.durS, r.distM, r.maxMps);
  f.close();
}

static bool readMeta(int id, RideInfo &r) {
  char p[24];
  txtPath(id, p);
  File f = FFat.open(p, FILE_READ);
  if (!f) return false;
  memset(&r, 0, sizeof(r));
  r.id = id; r.bike = -1; r.mph = true; r.state = RIDE_WAITING;
  while (f.available()) {
    String line = f.readStringUntil('\n');
    int eq = line.indexOf('=');
    if (eq < 0) continue;
    String k = line.substring(0, eq), v = line.substring(eq + 1);
    if (k == "start") strlcpy(r.start, v.c_str(), sizeof(r.start));
    else if (k == "bike") r.bike = v.toInt();
    else if (k == "unit") r.mph = v != "kph";
    else if (k == "state") r.state = v.toInt();
    else if (k == "dur") r.durS = v.toInt();
    else if (k == "dist") r.distM = v.toFloat();
    else if (k == "max") r.maxMps = v.toFloat();
  }
  f.close();
  return r.start[0] != 0;
}

static void removeRide(int id) {
  char p[24];
  binPath(id, p); FFat.remove(p);
  txtPath(id, p); FFat.remove(p);
}

// Ids of all rides on the device, oldest first.
static int allIds(int *ids, int maxCount) {
  int n = 0;
  File dir = FFat.open("/r");
  if (!dir) return 0;
  for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
    String name = f.name();
    f.close();
    if (!name.endsWith(".txt")) continue;
    int slash = name.lastIndexOf('/');
    int id = name.substring(slash + 1).toInt();
    if (id > 0 && n < maxCount) ids[n++] = id;
  }
  dir.close();
  for (int i = 1; i < n; i++)          // sort (ids grow with time)
    for (int j = i; j > 0 && ids[j] < ids[j - 1]; j--) { int t = ids[j]; ids[j] = ids[j - 1]; ids[j - 1] = t; }
  return n;
}

// Works out length, distance and top speed from the samples (after a power cut, or at the end).
static void summarize(RideInfo &r) {
  char p[24];
  binPath(r.id, p);
  File f = FFat.open(p, FILE_READ);
  r.durS = 0; r.distM = 0; r.maxMps = 0;
  if (!f) return;
  Sample s;
  float dist = 0;
  while (f.read((uint8_t *)&s, sizeof(s)) == sizeof(s)) {
    float mps = s.cms / 100.0f;
    dist += mps;                                  // one sample per second
    if (mps >= MOVING_MPS) { r.durS = s.t; r.distM = dist; }
    if (mps > r.maxMps) r.maxMps = mps;
  }
  f.close();
}

// Free space: drop the oldest uploaded (or refused) rides when memory runs low or
// more than KEEP_SENT are kept.
static void makeRoom() {
  static int ids[400];
  int n = allIds(ids, 400);
  int sent = 0;
  for (int i = 0; i < n; i++) {
    RideInfo r;
    if (readMeta(ids[i], r) && (r.state == RIDE_SENT || r.state == RIDE_REFUSED)) sent++;
  }
  for (int i = 0; i < n; i++) {
    if (sent <= KEEP_SENT && ridesFreeBytes() > KEEP_FREE) break;
    RideInfo r;
    if (!readMeta(ids[i], r)) { removeRide(ids[i]); continue; }
    if (r.state == RIDE_SENT || r.state == RIDE_REFUSED) { removeRide(ids[i]); sent--; }
  }
}

size_t ridesFreeBytes() {
  if (!ready) return 0;
  return FFat.totalBytes() - FFat.usedBytes();
}

bool ridesBegin() {
  if (!lock) lock = xSemaphoreCreateMutex();
  // The first start formats the memory (takes a few seconds).
  if (!FFat.begin(true)) { Serial.println("Ride storage: could not open the ffat partition"); return false; }
  if (!FFat.exists("/r")) FFat.mkdir("/r");
  ready = true;
  Lock l;
  int ids[400];
  int n = allIds(ids, 400);
  for (int i = 0; i < n; i++) {                 // rides cut off by a power cut or reset
    RideInfo r;
    if (!readMeta(ids[i], r)) { removeRide(ids[i]); continue; }
    if (r.state != RIDE_RECORDING) continue;
    summarize(r);
    if (r.durS < MIN_RIDE_S || r.distM < MIN_RIDE_M) { removeRide(r.id); continue; }
    r.state = RIDE_WAITING;
    writeMeta(r);
  }
  makeRoom();
  n = allIds(ids, 400);
  waitingCount = 0;
  for (int i = 0; i < n; i++) {
    RideInfo r;
    if (readMeta(ids[i], r) && r.state == RIDE_WAITING) waitingCount++;
  }
  Serial.printf("Ride storage: %d rides, %u KB free\n", n, (unsigned)(ridesFreeBytes() / 1024));
  return true;
}

bool ridesReady() { return ready; }
bool rideRecording() { return recording; }
uint32_t rideSeconds() { return recording ? curT : 0; }

bool rideStart(const char *startIso, int bikeId, bool mph) {
  if (!ready || recording) return false;
  Lock l;
  makeRoom();
  if (ridesFreeBytes() < 64 * 1024) return false;
  Preferences pr;
  pr.begin("rides", false);
  int id = pr.getInt("next", 1);
  pr.putInt("next", id + 1);
  pr.end();
  memset(&curInfo, 0, sizeof(curInfo));
  curInfo.id = id;
  strlcpy(curInfo.start, startIso, sizeof(curInfo.start));
  curInfo.bike = bikeId;
  curInfo.mph = mph;
  curInfo.state = RIDE_RECORDING;
  writeMeta(curInfo);
  char p[24];
  binPath(id, p);
  cur = FFat.open(p, FILE_WRITE);
  if (!cur) return false;
  recording = true;
  curT = lastMovingT = lastFlushT = 0;
  curDist = movingDist = curMax = 0;
  return true;
}

void rideSample(float mps, bool haveAlt, float altM) {
  if (!recording) return;
  Lock l;
  Sample s;
  s.t = (uint16_t)min<uint32_t>(curT, 65535);
  s.cms = (uint16_t)constrain(mps * 100.0f, 0.0f, 65000.0f);
  s.alt2 = haveAlt ? (int16_t)constrain(altM * 2.0f, -1000.0f, 18000.0f) : INT16_MIN;
  s.spare = 0;
  cur.write((const uint8_t *)&s, sizeof(s));
  curDist += mps;
  if (mps >= MOVING_MPS) { lastMovingT = curT; movingDist = curDist; }
  if (mps > curMax) curMax = mps;
  if (curT - lastFlushT >= 30) { cur.flush(); lastFlushT = curT; }   // at most 30 s lost on a power cut
  curT++;
}

void rideStop() {
  if (!recording) return;
  Lock l;
  recording = false;
  cur.close();
  curInfo.durS = lastMovingT;
  curInfo.distM = movingDist;
  curInfo.maxMps = curMax;
  if (curInfo.durS < MIN_RIDE_S || curInfo.distM < MIN_RIDE_M) {
    removeRide(curInfo.id);
    return;
  }
  curInfo.state = RIDE_WAITING;
  writeMeta(curInfo);
  waitingCount++;
}

int ridesList(RideInfo *out, int maxCount) {
  if (!ready) return 0;
  Lock l;
  static int ids[400];
  int n = allIds(ids, 400), k = 0;
  for (int i = n - 1; i >= 0 && k < maxCount; i--) {
    RideInfo r;
    if (readMeta(ids[i], r) && r.state != RIDE_RECORDING) out[k++] = r;
  }
  return k;
}

int ridesWaiting() { return waitingCount; }

bool rideNextWaiting(RideInfo &info) {
  if (!ready || waitingCount == 0) return false;
  Lock l;
  static int ids[400];
  int n = allIds(ids, 400);
  for (int i = 0; i < n; i++)
    if (readMeta(ids[i], info) && info.state == RIDE_WAITING) return true;
  return false;
}

void rideSetState(int id, int state) {
  Lock l;
  RideInfo r;
  if (!readMeta(id, r)) return;
  if (r.state == RIDE_WAITING && state != RIDE_WAITING && waitingCount > 0) waitingCount--;
  if (r.state != RIDE_WAITING && state == RIDE_WAITING) waitingCount++;
  r.state = state;
  writeMeta(r);
}

// {"title":"Ride","unit":"mph","startedAt":"…","durationS":…,"distanceM":…,
//  "samples":[{"t":0,"mps":1.23,"alt":45.5},…],"isPublic":false,"bikeId":12}
char *rideBuildJson(const RideInfo &info, size_t &len) {
  Lock l;
  char p[24];
  binPath(info.id, p);
  File f = FFat.open(p, FILE_READ);
  if (!f) return nullptr;
  uint32_t count = f.size() / sizeof(Sample);
  size_t cap = 400 + (size_t)count * 44;
  char *buf = (char *)ps_malloc(cap);
  if (!buf) { f.close(); return nullptr; }
  uint32_t dur = info.durS < 2 ? 2 : info.durS > RIDE_MAX_S ? RIDE_MAX_S : info.durS;
  float dist = min(info.distM, 89.0f * dur);
  size_t n = snprintf(buf, cap, "{\"title\":\"Ride\",\"unit\":\"%s\",\"startedAt\":\"%s\",\"durationS\":%lu,\"distanceM\":%.1f,\"samples\":[",
                      info.mph ? "mph" : "kph", info.start, (unsigned long)dur, dist);
  Sample s;
  uint32_t written = 0;
  while (f.read((uint8_t *)&s, sizeof(s)) == sizeof(s) && written < 14400) {
    if (s.t > dur) break;                         // the stop at the end isn't part of the ride
    float mps = min(s.cms / 100.0f, 89.0f);
    if (written) buf[n++] = ',';
    if (s.alt2 != INT16_MIN) n += snprintf(buf + n, cap - n, "{\"t\":%u,\"mps\":%.2f,\"alt\":%.1f}", s.t, mps, s.alt2 / 2.0f);
    else n += snprintf(buf + n, cap - n, "{\"t\":%u,\"mps\":%.2f}", s.t, mps);
    written++;
    if (n + 120 > cap) break;
  }
  f.close();
  if (info.bike > 0) n += snprintf(buf + n, cap - n, "],\"isPublic\":false,\"bikeId\":%d}", info.bike);
  else n += snprintf(buf + n, cap - n, "],\"isPublic\":false,\"bikeId\":null}");
  if (written < 2) { free(buf); return nullptr; }
  len = n;
  return buf;
}
