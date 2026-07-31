#include "net.h"
#include "config.h"
#include "store.h"
#include <WiFi.h>
#include <DNSServer.h>
#include <time.h>
#include "rtcds.h"

// ============================================================
//  WiFi + captive portal, written directly against the core.
//
//  This replaces ESPAsync_WiFiManager, which could not build here:
//  version 1.15.1 wants an AsyncDNSServer* and pins me-no-dev /
//  khoih-prog forks of AsyncTCP and ESPAsyncWebServer, while the
//  project vendored the esphome forks. The old code also created a
//  SECOND AsyncWebServer on port 80 for the portal and never
//  destroyed it, so the dashboard server's bind to :80 collided with
//  it — which is why the dashboard was unreachable after setup.
//
//  There is now exactly one AsyncWebServer in the whole firmware
//  (in webserver.cpp). This file owns the radio and the DNS hijack;
//  the portal's HTTP routes live on that single server.
// ============================================================

static DNSServer dns;

static bool     portalUp     = false;
static bool     dnsUp        = false;
static uint32_t lastRetry    = 0;
static bool     haveCreds    = false;
static String   credSsid, credPass;

static bool     wantReboot   = false;
static bool     wantWifiWipe = false;
static uint32_t actionAt     = 0;

static bool     scanWanted   = false;
static bool     scanRunning  = false;
static String   scanCache    = "[]";

static bool     ntpStarted   = false;
static bool     ntpSynced    = false;
static uint32_t lastRtcWrite = 0;

static const IPAddress AP_IP(192, 168, 4, 1);
static const IPAddress AP_MASK(255, 255, 255, 0);

// ------------------------------------------------------------
static void startPortal() {
    if (portalUp) return;
    portalUp = true;

    // AP_STA, not AP: the portal stays reachable while the ESP32 keeps
    // retrying the saved network in the background.
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAPConfig(AP_IP, AP_IP, AP_MASK);

    bool ok = strlen(AP_PASSWORD) >= 8
                ? WiFi.softAP(AP_SSID, AP_PASSWORD)
                : WiFi.softAP(AP_SSID);

    dns.setErrorReplyCode(DNSReplyCode::NoError);
    dnsUp = dns.start(53, "*", AP_IP);      // hijack every lookup

    Serial.printf("[NET] portal %s  SSID=%s  http://%s\n",
                  ok ? "up" : "FAILED", AP_SSID, AP_IP.toString().c_str());
    scanWanted = true;
}

static void stopPortal() {
    if (!portalUp) return;
    if (dnsUp) { dns.stop(); dnsUp = false; }
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    portalUp = false;
    Serial.println("[NET] portal closed");
}

static void startNtp() {
    if (ntpStarted) return;
    ntpStarted = true;
    long offset = (long)(settings.tzHours * 3600.0f);
    // Called before WiFi is up on purpose. configTime() both applies the
    // timezone offset and arms SNTP; doing it early means the offset is
    // already in effect for the time the DS3231 seeded, so the clock is
    // correct from the first second rather than only after a sync.
    configTime(offset, 0, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
    Serial.printf("[NET] timezone UTC%+.1f, SNTP armed\n", settings.tzHours);
}

static bool tryConnect(uint32_t timeoutMs) {
    if (!haveCreds) return false;

    Serial.printf("[NET] connecting to %s ...\n", credSsid.c_str());
    WiFi.begin(credSsid.c_str(), credPass.c_str());

    uint32_t start = millis();
    while (millis() - start < timeoutMs) {
        if (WiFi.status() == WL_CONNECTED) {
            Serial.printf("[NET] connected, IP %s (%d dBm)\n",
                          WiFi.localIP().toString().c_str(), WiFi.RSSI());
            return true;
        }
        delay(200);
    }
    Serial.println("[NET] connect timed out");
    return false;
}

// ------------------------------------------------------------
void netInit() {
    WiFi.persistent(false);         // we manage credentials ourselves
    WiFi.setAutoReconnect(true);
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);           // keeps the dashboard responsive

    startNtp();     // timezone first, so an RTC-seeded clock reads right

    haveCreds = storeLoadWifi(credSsid, credPass);

    if (!haveCreds) {
        Serial.println("[NET] no saved credentials");
        startPortal();
        return;
    }

    if (!tryConnect(WIFI_CONNECT_TIMEOUT_MS)) startPortal();
    lastRetry = millis();
}

// ------------------------------------------------------------
static void scanTick() {
    if (scanRunning) {
        int n = WiFi.scanComplete();
        if (n == WIFI_SCAN_RUNNING) return;

        if (n < 0) {                     // failed
            scanRunning = false;
            return;
        }

        // Build a compact JSON array, strongest first (the core already
        // sorts by RSSI on ESP32), capped so a busy area cannot blow up
        // the response size.
        String out = "[";
        int limit = n > 20 ? 20 : n;
        for (int i = 0; i < limit; i++) {
            String s = WiFi.SSID(i);
            if (s.length() == 0) continue;
            s.replace("\\", "\\\\");
            s.replace("\"", "\\\"");
            if (out.length() > 1) out += ',';
            out += "{\"s\":\"" + s + "\",\"r\":" + String(WiFi.RSSI(i))
                 + ",\"e\":" + String(WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? 0 : 1) + "}";
        }
        out += "]";

        scanCache = out;
        WiFi.scanDelete();
        scanRunning = false;
        Serial.printf("[NET] scan found %d networks\n", n);
        return;
    }

    if (scanWanted) {
        scanWanted  = false;
        scanRunning = true;
        WiFi.scanNetworks(true, false);      // async, hide hidden SSIDs
    }
}

// ------------------------------------------------------------
void netTick() {
    if (dnsUp) dns.processNextRequest();

    scanTick();

    // Deferred reboot / credential wipe. Doing either inside an HTTP
    // handler (as the old code did, complete with delay(400)) restarts
    // the chip mid-response and blocks the async task on the way out.
    if ((wantReboot || wantWifiWipe) && millis() >= actionAt) {
        if (wantWifiWipe) storeClearWifi();
        Serial.println("[NET] restarting");
        delay(50);
        ESP.restart();
    }

    bool connected = (WiFi.status() == WL_CONNECTED);

    if (connected) {
        if (portalUp) stopPortal();

        // SNTP has landed once the clock is past 2020. The DS3231 is
        // then trimmed from it, and again once a day after that.
        time_t now = time(NULL);
        if (now > 1700000000L) {
            if (!ntpSynced) {
                ntpSynced = true;
                Serial.printf("[NET] time synced: %s\n", netTimestamp().c_str());
                rtcSaveUtc(now);
                lastRtcWrite = millis();
            } else if (millis() - lastRtcWrite > 86400000UL) {
                rtcSaveUtc(now);
                lastRtcWrite = millis();
            }
        }
        return;
    }

    // Not connected. Retry the saved network on a slow timer, and make
    // sure the portal is available so the user always has a way in.
    if (millis() - lastRetry >= WIFI_RETRY_INTERVAL_MS) {
        lastRetry = millis();
        if (haveCreds) {
            Serial.println("[NET] retrying saved network");
            WiFi.begin(credSsid.c_str(), credPass.c_str());
        }
        if (!portalUp) startPortal();
    }
}

// ------------------------------------------------------------
uint8_t netStatus() {
    if (WiFi.status() == WL_CONNECTED) return NET_ONLINE;
    if (portalUp)                      return NET_PORTAL;
    return NET_OFFLINE;
}

bool   netPortalActive() { return portalUp && WiFi.status() != WL_CONNECTED; }
int    netRSSI()         { return (WiFi.status() == WL_CONNECTED) ? WiFi.RSSI() : 0; }

String netIP() {
    if (WiFi.status() == WL_CONNECTED) return WiFi.localIP().toString();
    if (portalUp)                      return WiFi.softAPIP().toString();
    return String("0.0.0.0");
}

String netSSID() {
    if (WiFi.status() == WL_CONNECTED) return WiFi.SSID();
    if (portalUp)                      return String(AP_SSID) + " (setup)";
    return String("-");
}

void netRequestScan()   { scanWanted = true; }
String netScanJson()    { return scanCache; }

void netRequestReboot() {
    wantReboot = true;
    actionAt   = millis() + 600;
}

void netRequestWifiReset() {
    wantWifiWipe = true;
    actionAt     = millis() + 600;
}

void netSaveCredentials(const String &ssid, const String &pass) {
    storeSaveWifi(ssid, pass);
    wantReboot = true;
    actionAt   = millis() + 1200;   // let the HTTP response flush first
}

// ------------------------------------------------------------
bool netTimeValid() { return ntpSynced || rtcHasTime(); }

uint8_t netTimeSource() {
    if (ntpSynced)    return TSRC_NTP;
    if (rtcHasTime()) return TSRC_RTC;
    return TSRC_UPTIME;
}

void netGetClock(int &hh, int &mm, int &ss) {
    struct tm t;
    if (netTimeValid() && getLocalTime(&t, 0)) {
        hh = t.tm_hour; mm = t.tm_min; ss = t.tm_sec;
        return;
    }
    // No DS3231 fitted and no NTP yet: show uptime rather than the
    // garbage the original code put on screen by calling rtc.now()
    // with no RTC present at all.
    uint32_t s = millis() / 1000UL;
    hh = (s / 3600UL) % 24UL;
    mm = (s / 60UL) % 60UL;
    ss =  s % 60UL;
}

String netTimestamp() {
    struct tm t;
    char buf[24];
    if (netTimeValid() && getLocalTime(&t, 0)) {
        strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &t);
        return String(buf);
    }
    int h, m, s;
    netGetClock(h, m, s);
    snprintf(buf, sizeof(buf), "up-%02d:%02d:%02d", h, m, s);
    return String(buf);
}
