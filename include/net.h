#pragma once
#include <Arduino.h>
#include "protocol.h"

void   netInit();
void   netTick();

uint8_t netStatus();          // NET_OFFLINE / NET_PORTAL / NET_ONLINE
bool   netPortalActive();
String netIP();
String netSSID();
int    netRSSI();

// Async WiFi scan. netRequestScan() only raises a flag; the scan itself
// runs from netTick(). WiFi.scanNetworks() blocks for seconds, so it must
// never be called from inside an HTTP handler.
void   netRequestScan();
String netScanJson();

// Deferred actions — safe to call from an HTTP handler.
void   netRequestReboot();
void   netRequestWifiReset();
void   netSaveCredentials(const String &ssid, const String &pass);

// Clock. Falls back to an uptime counter when NTP has never synced.
void    netGetClock(int &hh, int &mm, int &ss);
bool    netTimeValid();
uint8_t netTimeSource();      // TSRC_UPTIME / TSRC_RTC / TSRC_NTP
String netTimestamp();        // "YYYY-MM-DD HH:MM:SS"
