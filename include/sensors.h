#pragma once
#include <Arduino.h>

struct Readings {
    float  volts;        // RMS
    float  amps;         // RMS
    float  watts;        // real power (uses V/I phase, not V*I)
    float  va;           // apparent power
    float  pf;           // power factor, 0..1
    float  tempC;
    float  humidity;
    bool   dhtOk;
    bool   ctReversed;   // CT clamp is on backwards; harmless, cosmetic
    double energyKWh;
};

extern Readings rd;

void   sensorsInit();
void   sensorsTick();          // call every SENSOR_INTERVAL_MS
void   sensorsResetEnergy();
double sensorsCostRs();
