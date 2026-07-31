// ============================================================
//  HOME AUTOMATION — ESP32 BRAIN
//
//  Owns: 6 relays, 6 TTP223 touch inputs, ZMPT101B voltage,
//        ZMCT103 current, DHT11, 433MHz fan transmitter,
//        WiFi + captive portal + dashboard, flash energy log,
//        and the one-way UART feed to the Arduino TFT.
// ============================================================

#include <Arduino.h>
#include "config.h"
#include "store.h"
#include "relays.h"
#include "touch.h"
#include "sensors.h"
#include "rf.h"
#include "net.h"
#include "logger.h"
#include "rtcds.h"
#include "comms.h"
#include "webserver.h"

static uint32_t tSensor = 0;
static uint32_t tUart   = 0;

void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println("\n\n[BOOT] Home Automation — ESP32 brain");

    // Settings first: sensors need the calibration factors and net
    // needs the timezone.
    storeInit();

    // Relays and touch next, so local control is alive before we spend
    // up to 15 seconds trying to join a network.
    relaysInit();
    touchInit();

    rtcInit();          // DS3231 if fitted; seeds the system clock
    rfInit();
    sensorsInit();
    commsInit();
    loggerInit();

    netInit();          // connects, or brings up the setup portal
    webServerInit();    // dashboard and portal share this one server

    Serial.printf("[BOOT] ready. heap=%u  net=%u  ip=%s\n",
                  (unsigned)ESP.getFreeHeap(), netStatus(), netIP().c_str());
}

void loop() {
    uint32_t now = millis();

    touchTick();        // rising-edge detect + debounce
    rfTick();           // performs any queued 433MHz transmission
    netTick();          // DNS, reconnect, async scan, deferred reboot
    storeStateTick();   // debounced relay + fan persistence

    if (now - tSensor >= SENSOR_INTERVAL_MS) {
        tSensor = now;
        sensorsTick();  // ~100ms sampling window, then energy accrual
    }

    if (now - tUart >= UART_INTERVAL_MS) {
        tUart = now;
        commsSendFrame();
    }

    loggerTick();       // writes one CSV row per hour
}
