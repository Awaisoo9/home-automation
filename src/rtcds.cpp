#include "rtcds.h"
#include "config.h"
#include <sys/time.h>

#if USE_DS3231
#include <Wire.h>
#include <RTClib.h>

static RTC_DS3231 rtc;
static bool present = false;
static bool valid   = false;

bool rtcInit() {
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire.setClock(100000);

    present = rtc.begin(&Wire);
    if (!present) {
        Serial.println("[RTC] no DS3231 found - falling back to NTP");
        return false;
    }

    // lostPower() reads the oscillator-stop flag. It is set whenever
    // the chip has run without power and a backup cell, which means
    // whatever it is holding is meaningless.
    if (rtc.lostPower()) {
        Serial.println("[RTC] DS3231 present but time invalid (battery?)");
        valid = false;
        return false;
    }

    DateTime n = rtc.now();          // stored as UTC by rtcSaveUtc()
    if (n.year() < 2023 || n.year() > 2099) {
        Serial.printf("[RTC] implausible year %u - ignoring\n", n.year());
        valid = false;
        return false;
    }

    struct timeval tv;
    tv.tv_sec  = (time_t)n.unixtime();
    tv.tv_usec = 0;
    settimeofday(&tv, NULL);         // seed the system clock immediately

    valid = true;
    Serial.printf("[RTC] time restored: %04u-%02u-%02u %02u:%02u:%02u UTC\n",
                  n.year(), n.month(), n.day(), n.hour(), n.minute(), n.second());
    return true;
}

bool rtcPresent() { return present; }
bool rtcHasTime() { return present && valid; }

void rtcSaveUtc(time_t utc) {
    if (!present) return;
    rtc.adjust(DateTime((uint32_t)utc));
    valid = true;
    Serial.println("[RTC] DS3231 corrected from NTP");
}

#else   // USE_DS3231 == 0

bool rtcInit()      { return false; }
bool rtcPresent()   { return false; }
bool rtcHasTime()   { return false; }
void rtcSaveUtc(time_t) { }

#endif
