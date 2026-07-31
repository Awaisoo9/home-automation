#pragma once
#include <Arduino.h>
#include <time.h>

// ============================================================
//  DS3231 real time clock.
//
//  The RTC stores UTC, not local time. Local time is produced by the
//  timezone offset in Settings, so changing timezone never requires
//  touching the chip and there is no ambiguity about what is stored.
//
//  Boot order:
//    1. Read the DS3231 and seed the ESP32 system clock from it, so
//       the display has a real time within milliseconds of power-on.
//    2. When NTP later syncs, write the corrected UTC back to the
//       DS3231 so its drift is trimmed roughly once a day.
//
//  If no DS3231 is fitted everything still works; the clock just
//  falls back to NTP, and to an uptime counter before that.
// ============================================================

bool rtcInit();          // true if a DS3231 answered and held a sane time
bool rtcPresent();
bool rtcHasTime();       // present AND not flagged as having lost power
void rtcSaveUtc(time_t utc);
