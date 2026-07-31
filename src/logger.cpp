#include "logger.h"
#include "config.h"
#include "sensors.h"
#include "net.h"
#include <LittleFS.h>

// ============================================================
//  Energy log, in ESP32 flash.
//
//  The old design had the Arduino write records to the SD card in the
//  TFT shield while the ESP32's web server tried to read them from its
//  own (never initialised) SD object. Writer and reader sat on opposite
//  ends of a one-way UART, so the Logs tab and the CSV download could
//  never work no matter what else was fixed.
//
//  LittleFS on the ESP32 puts both on the same side of the link. The
//  min_spiffs partition reserves roughly 190KB; at ~40 bytes a row
//  that is thousands of hourly records.
//
//  The SD slot on the shield is deliberately unused — see README.
// ============================================================

static bool     fsOk    = false;
static uint32_t lastLog = 0;

void loggerInit() {
    fsOk = LittleFS.begin(true);            // true = format if unmounted
    if (!fsOk) {
        Serial.println("[LOG] LittleFS mount failed");
        return;
    }
    Serial.printf("[LOG] LittleFS %u/%u bytes used\n",
                  (unsigned)LittleFS.usedBytes(), (unsigned)LittleFS.totalBytes());

    if (!LittleFS.exists(LOG_PATH)) {
        File f = LittleFS.open(LOG_PATH, "w");
        if (f) { f.println("timestamp,kwh,cost_rs,volts,amps,watts,pf"); f.close(); }
    }
    lastLog = millis();
}

static void rotateIfNeeded() {
    File f = LittleFS.open(LOG_PATH, "r");
    if (!f) return;
    size_t sz = f.size();
    f.close();
    if (sz < LOG_MAX_BYTES) return;

    // Keep one previous generation and start fresh. Rewriting "the last
    // N lines" would mean buffering the file in RAM, which is a needless
    // spike when a single generation of history is plenty.
    if (LittleFS.exists(LOG_PATH_OLD)) LittleFS.remove(LOG_PATH_OLD);
    LittleFS.rename(LOG_PATH, LOG_PATH_OLD);

    File n = LittleFS.open(LOG_PATH, "w");
    if (n) { n.println("timestamp,kwh,cost_rs,volts,amps,watts,pf"); n.close(); }
    Serial.println("[LOG] rotated");
}

void loggerTick() {
    if (!fsOk) return;
    if (millis() - lastLog < LOG_INTERVAL_MS) return;
    lastLog = millis();

    rotateIfNeeded();

    File f = LittleFS.open(LOG_PATH, "a");
    if (!f) { Serial.println("[LOG] append failed"); return; }

    char line[128];
    snprintf(line, sizeof(line), "%s,%.4f,%.2f,%.1f,%.3f,%.1f,%.2f",
             netTimestamp().c_str(), rd.energyKWh, sensorsCostRs(),
             rd.volts, rd.amps, rd.watts, rd.pf);
    f.println(line);
    f.close();

    Serial.printf("[LOG] %s\n", line);
}

bool loggerReady() { return fsOk; }

size_t loggerSize() {
    if (!fsOk) return 0;
    File f = LittleFS.open(LOG_PATH, "r");
    if (!f) return 0;
    size_t s = f.size();
    f.close();
    return s;
}

void loggerClear() {
    if (!fsOk) return;
    LittleFS.remove(LOG_PATH);
    if (LittleFS.exists(LOG_PATH_OLD)) LittleFS.remove(LOG_PATH_OLD);
    File f = LittleFS.open(LOG_PATH, "w");
    if (f) { f.println("timestamp,kwh,cost_rs,volts,amps,watts,pf"); f.close(); }
    Serial.println("[LOG] cleared");
}
