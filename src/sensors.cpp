#include "sensors.h"
#include "config.h"
#include "store.h"
#include <DHT.h>
#include <math.h>

// ============================================================
//  Mains measurement
//
//  What was wrong before:
//
//  1. The current channel was written for an ACS712 — a Hall sensor
//     with a 2.5V quiescent output on a 5V rail. The code subtracted
//     a fixed 2500mV from a value it had already scaled to a 0-3300mV
//     range, so the difference was pinned around -850 forever. Result:
//     a constant fake ~4.6A that never responded to load. A ZMCT103 is
//     a current transformer: no quiescent output, no fixed offset, and
//     it is calibrated in amps-per-count, not mV-per-amp.
//
//  2. The voltage channel assumed the DC bias sat at exactly 2048
//     counts. It never does — it is set by the trimpot on the ZMPT101B
//     and drifts. Any error there showed up as a constant added voltage
//     that would not fall to zero.
//
//  3. sum was a signed 32-bit long accumulating 500 squared deviations
//     of up to 2048 each: a worst case of 2,097,152,000 against a limit
//     of 2,147,483,647. At 97.7% of the type's range, a slightly hot
//     signal wraps it negative and sqrt() returns NaN.
//
//  4. A fixed count of 500 free-running samples is not a whole number
//     of mains cycles, so every reading included a partial cycle and
//     jittered by several percent.
//
//  How it works now: one timed window (a whole number of cycles),
//  both channels sampled alternately, and a single pass that computes
//  mean, variance and covariance. Subtracting the mean auto-zeroes
//  each channel, and the covariance of V and I gives *real* power,
//  which is what your meter charges you for. V*I alone only gives
//  apparent power and over-reads on any inductive load like a fan.
// ============================================================

Readings rd;

static DHT dht(PIN_DHT, DHT_KIND);

static uint32_t lastDht    = 0;
static uint32_t lastEnergy = 0;

void sensorsInit() {
    analogReadResolution(12);                       // 0..4095
    analogSetPinAttenuation(PIN_ZMPT, ADC_11db);    // full ~0..3.1V span
    analogSetPinAttenuation(PIN_ZMCT, ADC_11db);

    dht.begin();

    memset(&rd, 0, sizeof(rd));
    rd.energyKWh = storeLoadEnergy();
    lastEnergy   = millis();

    Serial.printf("[SENSE] restored %.3f kWh\n", rd.energyKWh);
}

// ------------------------------------------------------------
static void sampleMains() {
    uint64_t sumV = 0, sumI = 0;
    uint64_t sumV2 = 0, sumI2 = 0, sumVI = 0;
    uint32_t n = 0;

    uint32_t start = millis();
    while (millis() - start < MAINS_WINDOW_MS) {
        uint32_t v = analogRead(PIN_ZMPT);
        uint32_t i = analogRead(PIN_ZMCT);
        sumV  += v;
        sumI  += i;
        sumV2 += (uint64_t)v * v;
        sumI2 += (uint64_t)i * i;
        sumVI += (uint64_t)v * i;
        n++;
    }
    if (n < 32) return;                 // window too short to trust

    const double N  = (double)n;
    const double mV = (double)sumV / N;
    const double mI = (double)sumI / N;

    // Variance = E[x^2] - E[x]^2. Rounding can push a silent channel
    // very slightly negative, hence the clamp.
    double varV = (double)sumV2 / N - mV * mV;
    double varI = (double)sumI2 / N - mI * mI;
    double cov  = (double)sumVI / N - mV * mI;
    if (varV < 0) varV = 0;
    if (varI < 0) varI = 0;

    double rmsVcounts = sqrt(varV);
    double rmsIcounts = sqrt(varI);

    bool vLive = rmsVcounts >= VOLT_NOISE_COUNTS;
    bool iLive = rmsIcounts >= AMP_NOISE_COUNTS;

    rd.volts = vLive ? (float)(rmsVcounts * settings.voltCal) : 0.0f;
    rd.amps  = iLive ? (float)(rmsIcounts * settings.ampCal)  : 0.0f;

    if (vLive && iLive) {
        double p = cov * settings.voltCal * settings.ampCal;
        rd.ctReversed = (p < 0);
        rd.watts = (float)fabs(p);
        rd.va    = rd.volts * rd.amps;
        rd.pf    = (rd.va > 1.0f) ? (rd.watts / rd.va) : 0.0f;
        if (rd.pf > 1.0f) rd.pf = 1.0f;     // calibration slop
    } else {
        rd.watts = 0.0f;
        rd.va    = 0.0f;
        rd.pf    = 0.0f;
        rd.ctReversed = false;
    }
}

// ------------------------------------------------------------
static void sampleDht() {
    if (millis() - lastDht < DHT_INTERVAL_MS) return;
    lastDht = millis();

    float t = dht.readTemperature();
    float h = dht.readHumidity();

    // Keep the last good reading instead of slamming to 0 on a single
    // failed read, which is common with a DHT11 and made the display
    // flicker between a real value and zero.
    if (!isnan(t) && !isnan(h)) {
        rd.tempC    = t;
        rd.humidity = h;
        rd.dhtOk    = true;
    } else {
        rd.dhtOk = false;
    }
}

// ------------------------------------------------------------
static void accumulateEnergy() {
    uint32_t now = millis();
    uint32_t dt  = now - lastEnergy;        // unsigned: rollover-safe
    lastEnergy   = now;

    if (dt == 0 || dt > 60000UL) return;    // ignore absurd gaps

    rd.energyKWh += ((double)rd.watts / 1000.0) * ((double)dt / 3600000.0);
    storeSaveEnergy(rd.energyKWh);
}

// ------------------------------------------------------------
void sensorsTick() {
    sampleMains();
    sampleDht();
    accumulateEnergy();
}

void sensorsResetEnergy() {
    rd.energyKWh = 0.0;
    storeSaveEnergy(0.0, true);
    Serial.println("[SENSE] energy counter reset");
}

double sensorsCostRs() {
    return rd.energyKWh * (double)settings.priceRs;
}
