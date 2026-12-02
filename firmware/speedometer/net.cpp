// Wi-Fi and RuckusHub. See net.h.
#include "net.h"
#include "rides.h"
#include "root_cas.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Preferences.h>
#include "esp_mac.h"

static const char *BASE = "https://ruckushub.me";
static const int MAX_BIKES = 20;

struct BikeEntry { int id; char label[40]; };

static SemaphoreHandle_t dataLock = nullptr;
struct DLock {
  DLock() { xSemaphoreTake(dataLock, portMAX_DELAY); }
  ~DLock() { xSemaphoreGive(dataLock); }
};

// Saved in flash (Preferences "net")
static String ssid, pass, token;
static bool wifiOn = true;
static char riderName[40] = "";
static BikeEntry bikes[MAX_BIKES];
static int bikeCount = 0;
static int selectedBike = -1;

static String userAgent = "RuckusHub-Speedometer";
// Network name the router shows: RuckusHub-Speedo- + the last 4 characters of the Wi-Fi
// MAC address (the same 4 as the set-up network), so each unit can be told apart.
static char hostName[32] = "RuckusHub-Speedo";
static char macTail[5] = "";
static volatile bool isRiding = false;
static volatile int hubState = HUB_NONE;
static char hubCode[12] = "";
static char hubMsg[48] = "";
static String deviceCode;
static volatile bool wantLink = false, wantCancel = false, wantUnlink = false, wantPortal = false, wantPortalStop = false;
static volatile bool wantWifiRestart = false, wantBikes = true;
static volatile bool uploading = false;
static volatile bool connectedFlag = false;
static volatile int rssi = -100;

// Set-up page
static WebServer *server = nullptr;
static DNSServer *dns = nullptr;
static volatile bool portal = false;
static volatile bool portalStarting = false;   // from the hold until the set-up network is up (scan takes a few s)
static char portalSsid[32] = "", portalPass[12] = "";
static unsigned long portalStart = 0;
static String scanOptions;
static volatile bool portalSaved = false;

static void setMsg(const char *m) { DLock l; strlcpy(hubMsg, m, sizeof(hubMsg)); }

// ---------------------------------------------------------------- storage
static void saveBikes() {
  String s;
  for (int i = 0; i < bikeCount; i++) { s += bikes[i].id; s += '|'; s += bikes[i].label; s += '\n'; }
  Preferences p;
  p.begin("net", false);
  p.putString("bikes", s);
  p.putInt("bike", selectedBike);
  p.putString("name", riderName);
  p.end();
}

static void loadAll() {
  Preferences p;
  p.begin("net", true);
  ssid = p.getString("ssid", "");
  pass = p.getString("pass", "");
  wifiOn = p.getBool("wifion", true);
  token = p.getString("token", "");
  String name = p.getString("name", "");
  String list = p.getString("bikes", "");
  selectedBike = p.getInt("bike", -1);
  p.end();
  strlcpy(riderName, name.c_str(), sizeof(riderName));
  bikeCount = 0;
  int start = 0;
  while (start < (int)list.length() && bikeCount < MAX_BIKES) {
    int nl = list.indexOf('\n', start);
    if (nl < 0) nl = list.length();
    String line = list.substring(start, nl);
    int bar = line.indexOf('|');
    if (bar > 0) {
      bikes[bikeCount].id = line.substring(0, bar).toInt();
      strlcpy(bikes[bikeCount].label, line.substring(bar + 1).c_str(), sizeof(bikes[0].label));
      bikeCount++;
    }
    start = nl + 1;
  }
  hubState = token.length() ? HUB_LINKED : HUB_NONE;
}

static void saveWifi() {
  Preferences p;
  p.begin("net", false);
  p.putString("ssid", ssid);
  p.putString("pass", pass);
  p.putBool("wifion", wifiOn);
  p.end();
}

static void saveToken() {
  Preferences p;
  p.begin("net", false);
  p.putString("token", token);
  p.end();
}

// ---------------------------------------------------------------- tiny JSON readers
// RuckusHub's answers are small and simple; this avoids needing another library.
static String jsonString(const String &js, const char *key, int from = 0) {
  String k = String("\"") + key + "\":";
  int i = js.indexOf(k, from);
  if (i < 0) return "";
  i += k.length();
  while (i < (int)js.length() && js[i] == ' ') i++;
  if (i >= (int)js.length() || js[i] != '"') return "";
  String out;
  for (i++; i < (int)js.length() && js[i] != '"'; i++) {
    char c = js[i];
    if (c == '\\' && i + 1 < (int)js.length()) {
      char e = js[++i];
      if (e == 'u') { out += '?'; i += 4; }      // non-ASCII: the screen font can't show it
      else if (e == 'n' || e == 't') out += ' ';
      else out += e;
    } else if ((uint8_t)c >= 0x80) {
      if (((uint8_t)c & 0xC0) == 0xC0) out += '?';   // first byte of a UTF-8 character
    } else {
      out += c;
    }
  }
  return out;
}

static long jsonNumber(const String &js, const char *key, int from = 0, long fallback = -1) {
  String k = String("\"") + key + "\":";
  int i = js.indexOf(k, from);
  if (i < 0) return fallback;
  return js.substring(i + k.length()).toInt();
}

// ---------------------------------------------------------------- HTTPS
static int httpPost(const char *path, const char *body, size_t len, String &resp, bool auth) {
  WiFiClientSecure client;
  client.setCACert(RUCKUSHUB_ROOT_CAS);
  HTTPClient http;
  if (!http.begin(client, String(BASE) + path)) return -1;
  http.setTimeout(30000);
  http.setUserAgent(userAgent);
  http.addHeader("Content-Type", "application/json");
  if (auth) http.addHeader("Authorization", "Bearer " + token);
  int code = http.POST((uint8_t *)body, len);
  resp = code > 0 ? http.getString() : "";
  http.end();
  return code;
}

static int httpGet(const char *path, String &resp) {
  WiFiClientSecure client;
  client.setCACert(RUCKUSHUB_ROOT_CAS);
  HTTPClient http;
  if (!http.begin(client, String(BASE) + path)) return -1;
  http.setTimeout(20000);
  http.setUserAgent(userAgent);
  http.addHeader("Authorization", "Bearer " + token);
  int code = http.GET();
  resp = code > 0 ? http.getString() : "";
  http.end();
  return code;
}

static void forgetLink(const char *why) {
  {
    DLock l;
    token = "";
    riderName[0] = 0;
    bikeCount = 0;
    selectedBike = -1;
  }
  saveToken();
  saveBikes();
  hubState = HUB_NONE;
  setMsg(why);
}

// ---------------------------------------------------------------- RuckusHub calls
static bool fetchMe() {
  String r;
  int code = httpGet("/api/app/me", r);
  if (code == 401) { forgetLink("Link again: RuckusHub refused the key"); return false; }
  if (code != 200) return false;
  BikeEntry list[MAX_BIKES];
  int n = 0;
  int at = r.indexOf("\"bikes\"");
  while (at >= 0 && n < MAX_BIKES) {
    int idAt = r.indexOf("\"id\":", at);
    if (idAt < 0) break;
    list[n].id = jsonNumber(r, "id", idAt);
    String label = jsonString(r, "label", idAt);
    strlcpy(list[n].label, label.length() ? label.c_str() : "Machine", sizeof(list[n].label));
    n++;
    at = idAt + 5;
  }
  String name = jsonString(r, "name");
  {
    DLock l;
    memcpy(bikes, list, sizeof(BikeEntry) * n);
    bikeCount = n;
    if (name.length()) strlcpy(riderName, name.c_str(), sizeof(riderName));
    bool found = false;
    for (int i = 0; i < n; i++) if (bikes[i].id == selectedBike) found = true;
    if (!found) selectedBike = -1;
  }
  saveBikes();
  return true;
}

static void runLink() {
  hubState = HUB_GETTING_CODE;
  setMsg("");
  String r;
  int code = httpPost("/api/device/code", "{\"name\":\"Speedometer device\"}", 30, r, false);
  if (code != 200) {
    hubState = token.length() ? HUB_LINKED : HUB_NONE;
    setMsg(code < 0 ? "Couldn't reach RuckusHub" : "RuckusHub said no: try later");
    return;
  }
  deviceCode = jsonString(r, "deviceCode");
  String uc = jsonString(r, "userCode");
  long interval = max(3L, jsonNumber(r, "interval", 0, 5));
  long life = jsonNumber(r, "expiresIn", 0, 900);
  { DLock l; strlcpy(hubCode, uc.c_str(), sizeof(hubCode)); }
  hubState = HUB_SHOW_CODE;
  unsigned long start = millis();
  while (millis() - start < (unsigned long)life * 1000UL) {
    for (int i = 0; i < interval * 10; i++) {
      if (wantCancel) { wantCancel = false; hubState = token.length() ? HUB_LINKED : HUB_NONE; return; }
      vTaskDelay(pdMS_TO_TICKS(100));
    }
    String body = "{\"deviceCode\":\"" + deviceCode + "\"}";
    code = httpPost("/api/device/token", body.c_str(), body.length(), r, false);
    if (code == 200 && jsonString(r, "status") == "linked") {
      String t = jsonString(r, "token");
      String name = jsonString(r, "name");
      { DLock l; token = t; strlcpy(riderName, name.c_str(), sizeof(riderName)); }
      saveToken();
      saveBikes();
      hubState = HUB_LINKED;
      setMsg("");
      fetchMe();
      return;
    }
    if (code == 410 || code == 400) break;          // expired
  }
  hubState = token.length() ? HUB_LINKED : HUB_NONE;
  setMsg("Code expired: hold Link again");
}

static void runUnlink() {
  if (token.length()) {
    String r;
    httpPost("/api/app/disconnect", "{}", 2, r, true);   // best effort
  }
  forgetLink("");
}

static unsigned long nextUploadMs = 0;
static int uploadFailures = 0;

static void tryUpload() {
  RideInfo ride;
  if (!rideNextWaiting(ride)) return;
  size_t len = 0;
  char *body = rideBuildJson(ride, len);
  if (!body) { rideSetState(ride.id, RIDE_REFUSED); return; }
  uploading = true;
  String r;
  int code = httpPost("/api/app/rides", body, len, r, true);
  free(body);
  uploading = false;
  if (code == 201 || code == 200) {
    rideSetState(ride.id, RIDE_SENT);
    uploadFailures = 0;
    setMsg("Ride uploaded");
  } else if (code == 401) {
    forgetLink("Link again: RuckusHub refused the key");
  } else if (code == 400) {
    rideSetState(ride.id, RIDE_REFUSED);           // RuckusHub won't take this one; don't retry forever
    String why = jsonString(r, "error");
    setMsg(why.length() ? why.c_str() : "RuckusHub refused a ride");
  } else {
    uploadFailures++;
    nextUploadMs = millis() + (uploadFailures < 3 ? 60000UL : 600000UL);
    setMsg("Upload failed: will retry");
  }
}

// ---------------------------------------------------------------- set-up page
static String htmlEscape(const String &s) {
  String o;
  for (char c : s) {
    if (c == '&') o += "&amp;";
    else if (c == '<') o += "&lt;";
    else if (c == '>') o += "&gt;";
    else if (c == '"') o += "&quot;";
    else if (c == '\'') o += "&#39;";
    else o += c;
  }
  return o;
}

static const char PAGE_HEAD[] PROGMEM =
  "<!doctype html><html><head><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>"
  "<title>Speedometer Wi-Fi</title><style>body{font:17px system-ui,sans-serif;background:#0b0b0c;color:#f2f2f3;margin:0;padding:24px 16px;max-width:520px}"
  "h1{font-size:24px;margin:0 0 4px}p{color:#a3a5ab}label{display:block;margin:16px 0 6px;font-weight:600}"
  "select,input{width:100%;box-sizing:border-box;font-size:18px;padding:10px;border-radius:8px;border:1px solid #333;background:#161618;color:#fff}"
  "button{margin-top:22px;width:100%;font-size:19px;font-weight:700;padding:14px;border:0;border-radius:10px;background:#f06a0f;color:#fff}"
  "small{color:#a3a5ab}</style></head><body>";

static void pageRoot() {
  String h = FPSTR(PAGE_HEAD);
  h += "<h1>RuckusHub Speedometer</h1><p>Connect the speedometer to your home Wi-Fi, so it can upload rides to RuckusHub "
       "and get updates. It only uses Wi-Fi when it's in range.</p><form method=post action=/save>"
       "<label for=n>Wi-Fi network</label><select id=n name=n>";
  h += scanOptions;
  h += "<option value=''>Other (type it below)</option></select>"
       "<label for=o>Other network name</label><input id=o name=o autocomplete=off autocapitalize=none>"
       "<label for=p>Password</label><input id=p name=p type=password autocomplete=off>"
       "<small>2.4 GHz networks only (most home routers have one).</small>"
       "<button type=submit>Save and connect</button></form></body></html>";
  server->send(200, "text/html", h);
}

static void pageSave() {
  String n = server->arg("o").length() ? server->arg("o") : server->arg("n");
  n.trim();
  if (!n.length()) { server->sendHeader("Location", "/"); server->send(303); return; }
  {
    DLock l;
    ssid = n.substring(0, 32);
    pass = server->arg("p").substring(0, 64);
    wifiOn = true;
  }
  saveWifi();
  String h = FPSTR(PAGE_HEAD);
  h += "<h1>Saved</h1><p>The speedometer is now connecting to <b>" + htmlEscape(ssid) +
       "</b>. Look at its screen: Settings &rarr; Wi-Fi shows when it's connected.</p>"
       "<p>You can close this page and go back to your normal Wi-Fi.</p></body></html>";
  server->send(200, "text/html", h);
  portalSaved = true;
}

static void portalBegin() {
  strlcpy(portalSsid, hostName, sizeof(portalSsid));
  snprintf(portalPass, sizeof(portalPass), "%08lu", (unsigned long)(esp_random() % 100000000UL));
  WiFi.disconnect(true);
  WiFi.setHostname(hostName);
  WiFi.mode(WIFI_AP_STA);
  int n = WiFi.scanNetworks();
  scanOptions = "";
  for (int i = 0; i < n && i < 20; i++) {
    String s = WiFi.SSID(i);
    if (!s.length() || scanOptions.indexOf("value='" + htmlEscape(s) + "'") >= 0) continue;
    scanOptions += "<option value='" + htmlEscape(s) + "'>" + htmlEscape(s) + "</option>";
  }
  WiFi.scanDelete();
  WiFi.softAP(portalSsid, portalPass);
  delay(200);
  dns = new DNSServer();
  dns->start(53, "*", WiFi.softAPIP());
  server = new WebServer(80);
  server->on("/", HTTP_GET, pageRoot);
  server->on("/save", HTTP_POST, pageSave);
  server->onNotFound([]() {                       // phones' "is there internet?" checks land here
    server->sendHeader("Location", "http://192.168.4.1/");
    server->send(302);
  });
  server->begin();
  portalStart = millis();
  portalSaved = false;
  portal = true;
}

static void portalEnd() {
  if (!portal) return;
  portal = false;
  if (server) { server->stop(); delete server; server = nullptr; }
  if (dns) { dns->stop(); delete dns; dns = nullptr; }
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  wantWifiRestart = true;
}

// ---------------------------------------------------------------- the network task
static void netTask(void *) {
  unsigned long lastAttempt = 0, attemptStart = 0, lastMe = 0;
  bool attempting = false, wasConnected = false;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(portal ? 10 : 200));
    unsigned long now = millis();

    if (wantPortal) {
      wantPortal = false;
      if (!portal) {
        wantPortalStop = false;                   // an old stop request mustn't end the new set-up
        attempting = false;
        Serial.println("Wi-Fi set-up: starting (scanning for networks)");
        portalBegin();
        Serial.printf("Wi-Fi set-up: network %s is up\n", portalSsid);
      }
      portalStarting = false;
    }
    if (portal) {
      dns->processNextRequest();
      server->handleClient();
      // Fresh clock reading: `now` was taken before portalBegin(), which scans for networks
      // for a few seconds, so now - portalStart would wrap around and end set-up at once.
      long openFor = (long)(millis() - portalStart);
      if (wantPortalStop || portalSaved || openFor > 10L * 60L * 1000L) {
        Serial.printf("Wi-Fi set-up: ended (%s)\n", portalSaved ? "network saved" : wantPortalStop ? "Stop held" : "10 minutes");
        if (portalSaved) vTaskDelay(pdMS_TO_TICKS(1500));   // let the phone get the "Saved" page
        wantPortalStop = false;
        portalEnd();
        lastAttempt = 0;
      }
      continue;
    }

    // Keep home Wi-Fi connected when it's set up and switched on
    bool want = wifiOn && ssid.length();
    if (wantWifiRestart) { wantWifiRestart = false; WiFi.disconnect(true); WiFi.mode(WIFI_OFF); attempting = false; lastAttempt = 0; }
    bool conn = want && WiFi.status() == WL_CONNECTED;
    connectedFlag = conn;
    if (conn) {
      rssi = WiFi.RSSI();
      attempting = false;
      if (!wasConnected) { wasConnected = true; wantBikes = true; }
    } else {
      if (wasConnected) { wasConnected = false; lastAttempt = now; }
      if (!want) {
        if (WiFi.getMode() != WIFI_OFF) { WiFi.disconnect(true); WiFi.mode(WIFI_OFF); }
        attempting = false;
      } else if (attempting) {
        if (now - attemptStart > 20000) {         // not found: radio off until the next try
          attempting = false;
          WiFi.disconnect(true);
          WiFi.mode(WIFI_OFF);
        }
      } else if (!lastAttempt || now - lastAttempt > (isRiding ? 180000UL : 60000UL)) {
        lastAttempt = attemptStart = now;
        attempting = true;
        WiFi.setHostname(hostName);               // before the radio starts, or it's ignored
        WiFi.mode(WIFI_STA);
        WiFi.setSleep(true);                      // modem sleep between packets: saves battery
        WiFi.begin(ssid.c_str(), pass.c_str());
      }
    }

    if (wantUnlink) { wantUnlink = false; if (conn) runUnlink(); else forgetLink(""); }
    if (wantCancel && hubState != HUB_SHOW_CODE) wantCancel = false;
    if (!conn) {
      if (wantLink) { wantLink = false; setMsg("Connect Wi-Fi first"); }
      continue;
    }
    if (wantLink) { wantLink = false; runLink(); continue; }
    if (hubState != HUB_LINKED) continue;
    if (wantBikes || now - lastMe > 30UL * 60UL * 1000UL) {
      wantBikes = false;
      lastMe = now;
      fetchMe();
      continue;
    }
    if (!isRiding && now >= nextUploadMs) {
      tryUpload();
      if (!rideRecording() && ridesWaiting() == 0) nextUploadMs = now + 30000;
    }
  }
}

// ---------------------------------------------------------------- public
void netBegin(const char *firmwareVersion) {
  dataLock = xSemaphoreCreateMutex();
  userAgent = String("RuckusHub-Speedometer/") + firmwareVersion;
  loadAll();
  uint8_t mac[6] = {0};
  esp_read_mac(mac, ESP_MAC_WIFI_STA);                    // the address the router sees
  snprintf(macTail, sizeof(macTail), "%02X%02X", mac[4], mac[5]);
  snprintf(hostName, sizeof(hostName), "RuckusHub-Speedo-%s", macTail);
  WiFi.setHostname(hostName);
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);
  WiFi.mode(WIFI_OFF);
  xTaskCreatePinnedToCore(netTask, "net", 16384, nullptr, 1, nullptr, 0);
}

void netSetRiding(bool r) { isRiding = r; }
const char *netHostname() { return hostName; }
void netStop() { portalEnd(); WiFi.disconnect(true); WiFi.mode(WIFI_OFF); }

bool netWifiConfigured() { return ssid.length() > 0; }
bool netWifiOn() { return wifiOn; }
void netSetWifiOn(bool on) { wifiOn = on; saveWifi(); wantWifiRestart = true; }
bool netWifiConnected() { return connectedFlag; }
int netWifiBars() {
  if (!connectedFlag) return 0;
  return rssi >= -60 ? 3 : rssi >= -70 ? 2 : 1;
}
void netWifiSsid(char *out, size_t n) { DLock l; strlcpy(out, ssid.c_str(), n); }

void netStartPortal() { if (!portal && !portalStarting) { portalStarting = true; wantPortal = true; } }
void netStopPortal() { if (portal) wantPortalStop = true; }
bool netPortalActive() { return portal || portalStarting; }
bool netPortalReady() { return portal; }
const char *netPortalSsid() { return portalSsid; }
const char *netPortalPass() { return portalPass; }

int netHubState() { return hubState; }
const char *netHubCode() { return hubCode; }
void netHubName(char *out, size_t n) { DLock l; strlcpy(out, riderName[0] ? riderName : "Rider", n); }
void netHubMessage(char *out, size_t n) { DLock l; strlcpy(out, hubMsg, n); }
void netLink() { wantLink = true; setMsg(""); }
void netCancelLink() { wantCancel = true; }
void netUnlink() { wantUnlink = true; }
bool netUploading() { return uploading; }

int netBikeCount() { return bikeCount; }
int netBikeId(int i) { DLock l; return i >= 0 && i < bikeCount ? bikes[i].id : -1; }
void netBikeLabel(int i, char *out, size_t n) {
  DLock l;
  strlcpy(out, i >= 0 && i < bikeCount ? bikes[i].label : "No bike", n);
}
int netSelectedBike() { return selectedBike; }
void netSelectNextBike() {
  {
    DLock l;
    int idx = -1;
    for (int i = 0; i < bikeCount; i++) if (bikes[i].id == selectedBike) idx = i;
    idx++;
    selectedBike = idx < bikeCount ? bikes[idx].id : -1;
  }
  Preferences p;
  p.begin("net", false);
  p.putInt("bike", selectedBike);
  p.end();
}
void netSelectedBikeLabel(char *out, size_t n) {
  DLock l;
  strlcpy(out, "No bike", n);
  for (int i = 0; i < bikeCount; i++) if (bikes[i].id == selectedBike) strlcpy(out, bikes[i].label, n);
}
