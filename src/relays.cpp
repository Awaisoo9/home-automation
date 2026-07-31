#include "relays.h"
#include "config.h"
#include "store.h"

const char *relayLabels[RELAY_COUNT] = RELAY_LABELS;

static const uint8_t RELAY_PIN[RELAY_COUNT] = {
    PIN_RELAY_1, PIN_RELAY_2, PIN_RELAY_3,
    PIN_RELAY_4, PIN_RELAY_5, PIN_RELAY_6
};

static bool state[RELAY_COUNT] = { false };

#if RELAY_ACTIVE_LOW
  #define LEVEL_ON   LOW
  #define LEVEL_OFF  HIGH
#else
  #define LEVEL_ON   HIGH
  #define LEVEL_OFF  LOW
#endif

void relaysInit() {
    for (uint8_t i = 0; i < RELAY_COUNT; i++) {
        // Drive the OFF level BEFORE switching the pin to an output.
        // Doing it the other way round (as the old code did) leaves a
        // brief window where the pin is an output at an undefined level
        // and the relays audibly click on every reset.
        digitalWrite(RELAY_PIN[i], LEVEL_OFF);
        pinMode(RELAY_PIN[i], OUTPUT);
        digitalWrite(RELAY_PIN[i], LEVEL_OFF);
        state[i] = false;
    }

    // Note: nothing the firmware does can fully prevent a click at
    // power-on, because the pins float from the moment power arrives
    // until setup() runs. Fit 10k pull-ups (active-low boards) from
    // each relay IN pin to its own VCC to hold them off during boot.

    uint8_t saved = storeLoadRelays();
    if (saved) {
        for (uint8_t i = 0; i < RELAY_COUNT; i++)
            if (saved & (1 << i)) setRelay(i, true);
        Serial.printf("[RELAY] restored mask 0x%02X\n", saved);
    }
}

void setRelay(uint8_t i, bool on) {
    if (i >= RELAY_COUNT) return;
    if (state[i] == on) return;
    state[i] = on;
    digitalWrite(RELAY_PIN[i], on ? LEVEL_ON : LEVEL_OFF);
    Serial.printf("[RELAY %u] %s (%s)\n", i + 1, on ? "ON" : "OFF", relayLabels[i]);
    storeMarkRelaysDirty(getRelayMask());
}

void toggleRelay(uint8_t i) {
    if (i >= RELAY_COUNT) return;
    setRelay(i, !state[i]);
}

bool getRelay(uint8_t i) {
    return (i < RELAY_COUNT) ? state[i] : false;
}

uint8_t getRelayMask() {
    uint8_t m = 0;
    for (uint8_t i = 0; i < RELAY_COUNT; i++)
        if (state[i]) m |= (1 << i);
    return m;
}
