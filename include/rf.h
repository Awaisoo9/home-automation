#pragma once
#include <Arduino.h>

enum FanSpeed : uint8_t { FAN_OFF = 0, FAN_LOW = 1, FAN_HIGH = 2, FAN_TURBO = 3 };

extern FanSpeed fanSpeed;

void        rfInit();

// Queues a transmission. Safe to call from an async HTTP handler:
// it only sets a flag. The actual send happens in rfTick() from loop().
void        rfRequestFan(FanSpeed speed);
void        rfCycleFan();
void        rfTick();

const char *fanSpeedName(FanSpeed speed);
