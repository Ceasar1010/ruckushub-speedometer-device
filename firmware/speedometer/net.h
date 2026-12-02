// Wi-Fi and RuckusHub: home Wi-Fi set-up from a phone, linking the speedometer to a
// RuckusHub account with a code, the garage bike list, and uploading finished rides.
// Everything that talks to the network runs in its own task on core 0, so the
// speedometer screen never waits for it.
#pragma once
#include <Arduino.h>

void netBegin(const char *firmwareVersion);
void netSetRiding(bool riding);   // no uploads and fewer Wi-Fi retries while riding
void netStop();                   // before power-off
const char *netHostname();        // "RuckusHub-Speedo-4F2A": the name the router shows

// ---- Wi-Fi ----
bool netWifiConfigured();
bool netWifiOn();
void netSetWifiOn(bool on);
bool netWifiConnected();
int netWifiBars();                // 1..3 when connected, 0 when not
void netWifiSsid(char *out, size_t n);

// Set-up: the speedometer makes its own Wi-Fi network; a phone joins it and opens a page.
void netStartPortal();
void netStopPortal();
bool netPortalActive();          // starting or running
bool netPortalReady();           // the set-up network is up (name and password valid)
const char *netPortalSsid();
const char *netPortalPass();

// ---- RuckusHub ----
enum { HUB_NONE = 0, HUB_GETTING_CODE, HUB_SHOW_CODE, HUB_LINKED };
int netHubState();
const char *netHubCode();                 // "ACDE-FG23" while HUB_SHOW_CODE
void netHubName(char *out, size_t n);     // rider's name when linked
void netHubMessage(char *out, size_t n);  // last error or status, may be empty
void netLink();
void netCancelLink();
void netUnlink();
bool netUploading();

// Garage machines (from RuckusHub, kept in flash). Index -1 = "No bike".
int netBikeCount();
int netBikeId(int index);
void netBikeLabel(int index, char *out, size_t n);
int netSelectedBike();                    // RuckusHub id, -1 = no bike
void netSelectNextBike();
void netSelectedBikeLabel(char *out, size_t n);
