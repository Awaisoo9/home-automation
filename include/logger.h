#pragma once
#include <Arduino.h>

void   loggerInit();
void   loggerTick();          // appends a row every LOG_INTERVAL_MS
bool   loggerReady();
size_t loggerSize();
void   loggerClear();
