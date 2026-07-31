#pragma once
#include <Arduino.h>

// ============================================================
//  Everything that survives a reboot, in one place.
//
//  The old code kept calibration factors in webserver.cpp while
//  sensors.cpp read the compile-time #defines instead, so the
//  Settings page had no effect on anything. Now there is exactly
//  one copy of each value and the sensor code reads it directly.
// ============================================================

struct Settings {
    float priceRs;   // Rs per kWh
    float voltCal;   // volts per ADC RMS count
    float ampCal;    // amps  per ADC RMS count
    float tzHours;   // UTC offset for NTP
};

extern Settings settings;

void storeInit();
void storeSaveSettings();

// Energy total. Saved on a timer, not on every update, to spare flash.
double storeLoadEnergy();
void   storeSaveEnergy(double kwh, bool force = false);

// Relay bitmask and fan speed. Both written a few seconds after the
// last change rather than immediately, to spare the flash.
uint8_t storeLoadRelays();
void    storeMarkRelaysDirty(uint8_t mask);

uint8_t storeLoadFan();
void    storeMarkFanDirty(uint8_t speed);

void    storeStateTick();

// WiFi credentials
bool   storeLoadWifi(String &ssid, String &pass);
void   storeSaveWifi(const String &ssid, const String &pass);
void   storeClearWifi();
