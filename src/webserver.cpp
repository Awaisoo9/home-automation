#include "webserver.h"
#include "config.h"
#include "web_ui.h"
#include "sensors.h"
#include "relays.h"
#include "rf.h"
#include "net.h"
#include "store.h"
#include "logger.h"
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include <LittleFS.h>

// ============================================================
//  One AsyncWebServer for the whole firmware — the dashboard and
//  the setup portal share it. The old code had a second instance
//  in wifi_manager.cpp, also on port 80, that was never destroyed.
//
//  Nothing in here blocks. Handlers validate, mutate a variable or
//  raise a flag, and return. RF transmission, credential writes and
//  restarts are all carried out from loop().
// ============================================================

static AsyncWebServer server(WEB_PORT);

// ------------------------------------------------------------
//  Parameter lookup that actually works for POST bodies.
//
//  hasParam(name) defaults to post=false, i.e. query string only.
//  The Settings page posts an x-www-form-urlencoded body, so every
//  lookup missed, every field kept its old value, and the handler
//  still returned 200 — the UI said "Settings saved" while silently
//  discarding all four values. Check the body first, then the query.
// ------------------------------------------------------------
static bool arg(AsyncWebServerRequest *req, const char *key, String &out) {
    if (req->hasParam(key, true))  { out = req->getParam(key, true)->value();  return true; }
    if (req->hasParam(key, false)) { out = req->getParam(key, false)->value(); return true; }
    return false;
}

static bool argFloat(AsyncWebServerRequest *req, const char *key,
                     float lo, float hi, float &out) {
    String s;
    if (!arg(req, key, s)) return false;
    float v = s.toFloat();
    if (!isfinite(v) || v < lo || v > hi) return false;
    out = v;
    return true;
}

static void sendJson(AsyncWebServerRequest *req, int code, const String &body) {
    AsyncWebServerResponse *r = req->beginResponse(code, "application/json", body);
    r->addHeader("Cache-Control", "no-store");
    req->send(r);
}

static void ok(AsyncWebServerRequest *req) {
    sendJson(req, 200, "{\"ok\":true}");
}

static void fail(AsyncWebServerRequest *req, int code, const char *msg) {
    sendJson(req, code, String("{\"ok\":false,\"error\":\"") + msg + "\"}");
}

// ------------------------------------------------------------
void webServerInit() {

    // ---- root: portal page during setup, dashboard once online ----
    server.on("/", HTTP_GET, [](AsyncWebServerRequest *req) {
        if (netPortalActive()) req->send_P(200, "text/html", PORTAL_HTML);
        else                   req->send_P(200, "text/html", INDEX_HTML);
    });

    // ---- live status -------------------------------------------
    server.on("/api/status", HTTP_GET, [](AsyncWebServerRequest *req) {
        int hh, mm, ss;
        netGetClock(hh, mm, ss);

        JsonDocument doc;                   // ArduinoJson 7 API
        doc["V"]    = lroundf(rd.volts);
        doc["A"]    = serialized(String(rd.amps, 2));
        doc["W"]    = lroundf(rd.watts);
        doc["VA"]   = lroundf(rd.va);
        doc["pf"]   = serialized(String(rd.pf, 2));
        doc["T"]    = lroundf(rd.tempC);
        doc["H"]    = lroundf(rd.humidity);
        doc["dht"]  = rd.dhtOk;
        doc["ctr"]  = rd.ctReversed;
        doc["kwh"]  = serialized(String(rd.energyKWh, 3));
        doc["rs"]   = serialized(String(sensorsCostRs(), 1));
        doc["r"]    = getRelayMask();
        doc["fan"]  = (uint8_t)fanSpeed;
        doc["hh"]   = hh;
        doc["mm"]   = mm;
        doc["ss"]   = ss;
        doc["tok"]  = netTimeValid();
        doc["tsrc"] = netTimeSource();
        doc["net"]  = netStatus();
        doc["ip"]   = netIP();
        doc["ssid"] = netSSID();
        doc["rssi"] = netRSSI();
        doc["up"]   = (uint32_t)(millis() / 1000UL);
        doc["heap"] = (uint32_t)ESP.getFreeHeap();

        // Labels come from config.h, so the TFT and the browser can no
        // longer disagree about what relay 6 is called.
        JsonArray l = doc["labels"].to<JsonArray>();
        for (uint8_t i = 0; i < RELAY_COUNT; i++) l.add(relayLabels[i]);

        String out;
        serializeJson(doc, out);
        sendJson(req, 200, out);
    });

    // ---- relay -------------------------------------------------
    server.on("/api/relay", HTTP_POST, [](AsyncWebServerRequest *req) {
        String id, st;
        if (!arg(req, "id", id) || !arg(req, "state", st))
            return fail(req, 400, "missing id or state");

        long i = id.toInt();
        if (i < 0 || i >= RELAY_COUNT) return fail(req, 400, "bad id");

        setRelay((uint8_t)i, st.toInt() == 1);
        ok(req);
    });

    // ---- fan (queued, never transmits inline) ------------------
    server.on("/api/fan", HTTP_POST, [](AsyncWebServerRequest *req) {
        String sp;
        if (!arg(req, "speed", sp)) return fail(req, 400, "missing speed");
        long s = sp.toInt();
        if (s < 0 || s > 3) return fail(req, 400, "bad speed");
        rfRequestFan((FanSpeed)s);
        ok(req);
    });

    // ---- settings ----------------------------------------------
    server.on("/api/settings", HTTP_GET, [](AsyncWebServerRequest *req) {
        JsonDocument doc;
        doc["price"] = serialized(String(settings.priceRs, 2));
        doc["vcal"]  = serialized(String(settings.voltCal, 4));
        doc["ical"]  = serialized(String(settings.ampCal, 5));
        doc["tz"]    = serialized(String(settings.tzHours, 1));
        String out;
        serializeJson(doc, out);
        sendJson(req, 200, out);
    });

    server.on("/api/settings", HTTP_POST, [](AsyncWebServerRequest *req) {
        Settings next = settings;
        int changed = 0;

        if (argFloat(req, "price", 0.5f,     999.0f, next.priceRs)) changed++;
        if (argFloat(req, "vcal",  0.0001f,    5.0f, next.voltCal)) changed++;
        if (argFloat(req, "ical",  0.00001f,   1.0f, next.ampCal))  changed++;
        if (argFloat(req, "tz",  -12.0f,      14.0f, next.tzHours)) changed++;

        if (!changed) return fail(req, 400, "no valid fields");

        settings = next;
        storeSaveSettings();    // NVS write; a few ms, safe enough here
        ok(req);
    });

    // ---- maintenance -------------------------------------------
    server.on("/api/energy-reset", HTTP_POST, [](AsyncWebServerRequest *req) {
        sensorsResetEnergy();
        ok(req);
    });

    server.on("/api/logs-clear", HTTP_POST, [](AsyncWebServerRequest *req) {
        loggerClear();
        ok(req);
    });

    server.on("/api/reboot", HTTP_POST, [](AsyncWebServerRequest *req) {
        ok(req);
        netRequestReboot();     // happens in loop(), after this flushes
    });

    server.on("/api/wifi-reset", HTTP_POST, [](AsyncWebServerRequest *req) {
        ok(req);
        netRequestWifiReset();
    });

    // ---- log file ----------------------------------------------
    server.on("/api/logs.csv", HTTP_GET, [](AsyncWebServerRequest *req) {
        if (!loggerReady() || !LittleFS.exists(LOG_PATH)) {
            req->send(200, "text/csv", "timestamp,kwh,cost_rs,volts,amps,watts,pf\n");
            return;
        }
        bool download = req->hasParam("dl");
        req->send(LittleFS, LOG_PATH, "text/csv", download);
    });

    // ---- portal endpoints --------------------------------------
    server.on("/api/scan", HTTP_GET, [](AsyncWebServerRequest *req) {
        netRequestScan();       // async; results collected in netTick()
        ok(req);
    });

    server.on("/api/scan-result", HTTP_GET, [](AsyncWebServerRequest *req) {
        sendJson(req, 200, netScanJson());
    });

    server.on("/api/wifi-save", HTTP_POST, [](AsyncWebServerRequest *req) {
        String ssid, pass;
        if (!arg(req, "ssid", ssid) || ssid.length() == 0)
            return fail(req, 400, "missing ssid");
        arg(req, "pass", pass);
        if (ssid.length() > 32 || pass.length() > 63)
            return fail(req, 400, "too long");

        ok(req);
        netSaveCredentials(ssid, pass);   // saves, then reboots from loop()
    });

    // ---- captive portal catch-all ------------------------------
    server.onNotFound([](AsyncWebServerRequest *req) {
        if (netPortalActive()) {
            // Android, iOS and Windows all probe a well-known URL to
            // decide whether a network is "captive". Redirecting every
            // unknown path is what makes the setup page pop up by itself.
            AsyncWebServerResponse *r = req->beginResponse(302, "text/plain", "");
            r->addHeader("Location", String("http://") + netIP() + "/");
            req->send(r);
            return;
        }
        req->send(404, "text/plain", "Not found");
    });

    server.begin();
    Serial.printf("[WEB] listening on http://%s/\n", netIP().c_str());
}
