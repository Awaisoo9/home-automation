#include "rf.h"
#include "config.h"
#include "store.h"
#include <RCSwitch.h>

// ============================================================
//  Transmit only.
//
//  The old code called enableReceive() on a pin with no receiver
//  attached, which meant an interrupt firing on floating-pin noise.
//  Worse, its receive handler called setFanSpeed(), which called
//  sendFanCode() — so any code it heard was immediately echoed back
//  out on the air. Both problems are gone: there is no RX path.
//
//  Transmission is queued rather than immediate. RCSwitch::send()
//  blocks for tens of milliseconds per frame, and the old code did
//  three sends of ten repeats each (~670ms) directly inside the
//  /api/fan HTTP callback — long enough to starve the AsyncTCP task
//  and trip the watchdog.
// ============================================================

FanSpeed fanSpeed = FAN_OFF;

static RCSwitch  rf;
static bool      pending    = false;
static FanSpeed  pendingSpd = FAN_OFF;
static uint32_t  sendAt     = 0;     // 0 = as soon as possible

static uint32_t codeFor(FanSpeed s) {
    switch (s) {
        case FAN_LOW:   return FAN_CODE_LOW;
        case FAN_HIGH:  return FAN_CODE_HIGH;
        case FAN_TURBO: return FAN_CODE_TURBO;
        case FAN_OFF:
        default:        return FAN_CODE_OFF;
    }
}

void rfInit() {
    rf.enableTransmit(PIN_RF_TX);
    // Order matters: setProtocol() resets the pulse length to that
    // protocol's default, so setPulseLength() has to come after it.
    rf.setProtocol(RF_PROTOCOL);
    rf.setPulseLength(RF_PULSE_LENGTH);
    rf.setRepeatTransmit(RF_REPEATS);
    Serial.printf("[RF] TX on GPIO%d, protocol %d, %dus, x%d\n",
                  PIN_RF_TX, RF_PROTOCOL, RF_PULSE_LENGTH, RF_REPEATS);

#if FAN_RESTORE_ON_BOOT
    // Relays come back by driving a pin, but the fan lives behind its
    // own RF receiver, so restoring it means re-sending the code. That
    // has to wait: after a power cut the fan module is still booting
    // and would simply miss a command sent immediately.
    FanSpeed saved = (FanSpeed)storeLoadFan();
    if (saved != FAN_OFF) {
        fanSpeed   = saved;          // report it straight away
        pendingSpd = saved;
        pending    = true;
        sendAt     = millis() + FAN_RESTORE_DELAY_MS;
        Serial.printf("[RF] will restore fan %s in %lums\n",
                      fanSpeedName(saved), (unsigned long)FAN_RESTORE_DELAY_MS);
    }
#endif
}

void rfRequestFan(FanSpeed s) {
    if (s > FAN_TURBO) return;
    pendingSpd = s;
    pending    = true;
    sendAt     = 0;
    storeMarkFanDirty((uint8_t)s);   // debounced write, same as the relays
}

void rfCycleFan() {
    rfRequestFan((FanSpeed)((fanSpeed + 1) & 0x03));
}

void rfTick() {
    if (!pending) return;
    if (sendAt && (int32_t)(millis() - sendAt) < 0) return;   // restore pending
    pending = false;
    sendAt  = 0;

    uint32_t code = codeFor(pendingSpd);
    rf.send(code, RF_BIT_LENGTH);
    fanSpeed = pendingSpd;

    Serial.printf("[RF] sent %lu -> fan %s\n",
                  (unsigned long)code, fanSpeedName(fanSpeed));
}

const char *fanSpeedName(FanSpeed s) {
    switch (s) {
        case FAN_OFF:   return "OFF";
        case FAN_LOW:   return "Low";
        case FAN_HIGH:  return "High";
        case FAN_TURBO: return "Turbo";
        default:        return "?";
    }
}
