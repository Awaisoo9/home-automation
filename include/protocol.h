#pragma once
#include <stdint.h>
#include <stddef.h>

// ============================================================
//  ESP32 -> Arduino UNO link
//
//  Keep byte-identical in both projects:
//      ESP32_Brain/include/protocol.h
//      Arduino_TFT/include/protocol.h
//
//  Frame:   *<f0>|<f1>|...|<f14>|<CS>\n
//
//  CS is two hex digits: XOR of the payload, where the payload is
//  everything after the '*' up to (but not including) the final '|'.
//
//  NO FLOATS CROSS THIS LINK. Every value is a scaled integer.
//  Pulling atof() and dtostrf() into an ATmega328P drags in AVR's
//  float parsing and formatting, which together cost roughly 2.5KB
//  of a 32KB flash. Sending centiamps instead of "1.45" and placing
//  the decimal point with integer division costs nothing.
// ============================================================

#define FRAME_START     '*'
#define FRAME_SEP       '|'
#define FRAME_BUF_LEN   112
#define FRAME_FIELDS    16

enum FrameField {
    F_VOLT = 0,   // int   volts RMS
    F_CAMP,       // int   CENTIamps      (145 = 1.45 A)
    F_WATT,       // int   real watts
    F_PF,         // int   power factor x100 (98 = 0.98)
    F_TEMP,       // int   degrees C
    F_HUM,        // int   percent RH
    F_MWH,        // long  MILLI-kWh      (12345 = 12.345 kWh)
    F_COST,       // long  whole rupees
    F_RMASK,      // int   relay bitmask, bit0 = relay 1
    F_HH,         // int   0-23
    F_MM,         // int   0-59
    F_SS,         // int   0-59
    F_FAN,        // int   0=off 1=low 2=high 3=turbo
    F_NET,        // int   see below
    F_TSRC,       // int   where the clock came from: see TSRC_*
    F_IP          // str   dotted quad, or "-" when offline
};

// Values for F_TSRC
#define TSRC_UPTIME   0   // no RTC, no NTP yet: showing time since boot
#define TSRC_RTC      1   // DS3231
#define TSRC_NTP      2   // NTP, and the DS3231 has been corrected from it

// Values for F_NET
#define NET_OFFLINE   0
#define NET_PORTAL    1
#define NET_ONLINE    2

#define UART_BAUD     9600

static inline uint8_t frameChecksum(const char *p, size_t len) {
    uint8_t c = 0;
    for (size_t i = 0; i < len; i++) c ^= (uint8_t)p[i];
    return c;
}
