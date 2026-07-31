#include "touch.h"
#include "config.h"
#include "relays.h"
#include "rf.h"

static const uint8_t TOUCH_PIN[6] = {
    PIN_TOUCH_1, PIN_TOUCH_2, PIN_TOUCH_3,
    PIN_TOUCH_4, PIN_TOUCH_5, PIN_TOUCH_6
};

static bool     last[6]   = { false };
static uint32_t lastMs[6] = { 0 };

void touchInit() {
    for (uint8_t i = 0; i < 6; i++) pinMode(TOUCH_PIN[i], INPUT);

    // GPIO 36 and 39 (touch 1 and 2) are input-only and have no
    // internal pull resistors, so an unplugged sensor floats and will
    // fire at random. Fit an external 100k to GND on each.
}

void touchTick() {
    uint32_t now = millis();

    for (uint8_t i = 0; i < 6; i++) {
        bool pressed = digitalRead(TOUCH_PIN[i]);

        // Rising edge only, with a debounce guard.
        if (pressed && !last[i] && (now - lastMs[i] > TOUCH_DEBOUNCE_MS)) {
            lastMs[i] = now;

#if TOUCH6_CYCLES_FAN
            if (i == 5) {
                rfCycleFan();
                Serial.println("[TOUCH 6] fan speed cycle");
            } else {
                toggleRelay(i);
            }
#else
            toggleRelay(i);
#endif
        }
        last[i] = pressed;
    }
}
