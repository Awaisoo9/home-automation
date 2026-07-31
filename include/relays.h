#pragma once
#include <Arduino.h>

#define RELAY_COUNT 6

extern const char *relayLabels[RELAY_COUNT];

void    relaysInit();
void    setRelay(uint8_t index, bool on);
void    toggleRelay(uint8_t index);
bool    getRelay(uint8_t index);
uint8_t getRelayMask();
