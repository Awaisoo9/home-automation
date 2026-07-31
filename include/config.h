#pragma once
// ============================================================
//  config.h — pins, defaults, tunables
//
//  PIN MAP NOTE: every relay pin here is a "safe" ESP32 output.
//  The old map used GPIO 2/5/15 (strapping pins, which glitch or
//  drive a signal during boot) and GPIO 12 (MTDI — held HIGH at
//  reset it selects 1.8V flash and the chip will NOT boot).
//  Do not move relays or touch inputs onto 0, 2, 5, 12, 15.
// ============================================================

// ---- Relay outputs (all safe GPIOs) ------------------------
#define PIN_RELAY_1     14
#define PIN_RELAY_2     27
#define PIN_RELAY_3     26
#define PIN_RELAY_4     25
#define PIN_RELAY_5     19
#define PIN_RELAY_6     18
// Most cheap relay boards are active LOW (IN pulled low = coil on).
#define RELAY_ACTIVE_HIGH      1
// Restore the last relay states from flash after a reboot.
#define RELAY_RESTORE_ON_BOOT 1

// Restore the last fan speed too, by re-sending its RF code a few
// seconds after boot. The delay matters: if mains was cut, the fan's
// own receiver is still powering up and would miss the command.
#define FAN_RESTORE_ON_BOOT   1
#define FAN_RESTORE_DELAY_MS  4000UL

// ---- TTP223 touch inputs -----------------------------------
//  36 and 39 are input-only pins with NO internal pull resistors.
//  A TTP223 drives its output actively so this is fine, but if a
//  sensor is unplugged the pin floats and will trigger randomly.
//  Fit a 100k resistor to GND on each of those two lines.
#define PIN_TOUCH_1     13
#define PIN_TOUCH_2     12
#define PIN_TOUCH_3     33
#define PIN_TOUCH_4     32
#define PIN_TOUCH_5     35
#define PIN_TOUCH_6     34


// 0 = touch 6 toggles relay 6 (fan mains power)
// 1 = touch 6 cycles the RF fan speed OFF -> Low -> High -> Turbo
#define TOUCH6_CYCLES_FAN 0

// ---- Analogue front end (both on ADC1) ---------------------
//  ADC2 is unusable whenever WiFi is active, so both mains
//  channels MUST stay on ADC1 (GPIO 32-39).
#define PIN_ZMPT        39      // ZMPT101B voltage
#define PIN_ZMCT        36      // ZMCT103 5A current transformer

// ---- DS3231 real time clock --------------------------------
//  GPIO 18 and 5 are the only pins left free, so the RTC goes there
//  and nothing you have already wired has to move.
//
//  GPIO 5 is a strapping pin that emits a short pulse train during
//  boot. On SCL that is harmless: I2C only starts a transaction when
//  SDA falls while SCL is high, and SDA (GPIO 18) idles high, so no
//  START condition can be formed and the DS3231 ignores the noise.
//
//  Fit 4.7k pull-ups from both lines to 3.3V. Most DS3231 breakout
//  boards already have them.
#define PIN_I2C_SDA     21
#define PIN_I2C_SCL     22
#define USE_DS3231       1

// ---- Other peripherals -------------------------------------
#define PIN_DHT         23
#define DHT_KIND        DHT11
#define PIN_RF_TX       4
#define PIN_UART_TX     17      // -> Arduino UNO D0 (RX)
#define PIN_UART_RX     16      // unused today; reserved for acks

// ============================================================
//  Calibration defaults (all overridable from the web UI)
// ============================================================

// Volts of mains per 1 count of ADC RMS.
// Rough starting point for a ZMPT101B trimmed to ~1V peak at 230V.
// You MUST calibrate this against a known meter — see README.
#define DEFAULT_VOLT_CAL    0.2620f

// Amps of mains per 1 count of ADC RMS.
// ZMCT103C is 5A:5mA (1000:1). With a 200R burden resistor, 5A gives
// ~1.0V RMS ~= 1241 counts, so 5/1241 ~= 0.00403.
#define DEFAULT_AMP_CAL     0.00403f

#define DEFAULT_PRICE_RS    16.0f   // Rs per kWh
#define DEFAULT_TZ_HOURS     5.0f   // PKT = UTC+5, no DST

// Below these RMS counts we report a hard zero, so an idle system
// shows 0.00 A instead of a few tens of milliamps of ADC noise.
#define VOLT_NOISE_COUNTS   8.0
#define AMP_NOISE_COUNTS    6.0

// ============================================================
//  RF fan codes (32-bit, protocol 1)
// ============================================================
//  Stored unsigned. The old config used signed longs, so if you
//  captured these with a sketch that printed a signed value:
//      -128757185 == 4166210111
#define FAN_CODE_OFF    4166210351   // was -128756945
#define FAN_CODE_LOW    4166211491UL   // was -128755805
#define FAN_CODE_HIGH   4166211148   // was -128757185
#define FAN_CODE_TURBO  4166212372  // was -128754924

#define RF_BIT_LENGTH     32
#define RF_PROTOCOL        1
#define RF_PULSE_LENGTH  250
#define RF_REPEATS         10    // RCSwitch default is 10 = far too slow

// ============================================================
//  WiFi / portal
// ============================================================
#define AP_SSID              "HomeAuto-Setup"
#define AP_PASSWORD          "12345678"     // >= 8 chars, or "" for open
#define WIFI_CONNECT_TIMEOUT_MS   15000UL
#define WIFI_RETRY_INTERVAL_MS   30000UL
#define WEB_PORT             80

// ============================================================
//  Timing
// ============================================================
#define MAINS_WINDOW_MS       100UL   // 5 whole cycles at 50Hz
#define SENSOR_INTERVAL_MS   2000UL
#define DHT_INTERVAL_MS      3000UL   // DHT11 needs >= 2s between reads
#define UART_INTERVAL_MS     1000UL
#define TOUCH_DEBOUNCE_MS     250UL
#define ENERGY_SAVE_MS     900000UL   // persist kWh every 15 min
#define RELAY_SAVE_MS        3000UL   // debounce relay-state writes
#define LOG_INTERVAL_MS    3600000UL  // one CSV row per hour

// ============================================================
//  Flash logging (LittleFS)
// ============================================================
#define LOG_PATH        "/powerlog.csv"
#define LOG_PATH_OLD    "/powerlog.old"
#define LOG_MAX_BYTES   96000UL       // rotate past this; min_spiffs gives ~190KB

// ---- Relay labels ------------------------------------------
//  Single source of truth. The TFT and the web UI both read these
//  (the web UI over /api/status), so they can no longer disagree.
#define RELAY_LABELS { "Light 1", "Light 2", "Light 3", \
                       "Socket 1", "Socket 2", "Fan Power" }
