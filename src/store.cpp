#include "store.h"
#include "config.h"
#include <Preferences.h>

Settings settings;

static Preferences prefs;

static uint32_t lastEnergySave = 0;
static double   savedEnergy    = -1.0;

static uint8_t  pendingRelays  = 0;
static uint8_t  pendingFan     = 0;
static uint32_t stateDirtyAt   = 0;
static bool     relayDirty     = false;
static bool     fanDirty       = false;

// ------------------------------------------------------------
void storeInit() {
    // Opening read-write creates the namespace if it does not exist yet.
    // (Opening read-only on a fresh chip fails and logs a scary error.)
    prefs.begin("ha", false);

    settings.priceRs = prefs.getFloat("price", DEFAULT_PRICE_RS);
    settings.voltCal = prefs.getFloat("vcal",  DEFAULT_VOLT_CAL);
    settings.ampCal  = prefs.getFloat("ical",  DEFAULT_AMP_CAL);
    settings.tzHours = prefs.getFloat("tz",    DEFAULT_TZ_HOURS);

    prefs.end();

    Serial.printf("[STORE] price=%.2f vcal=%.5f ical=%.6f tz=%.1f\n",
                  settings.priceRs, settings.voltCal,
                  settings.ampCal, settings.tzHours);
}

void storeSaveSettings() {
    prefs.begin("ha", false);
    prefs.putFloat("price", settings.priceRs);
    prefs.putFloat("vcal",  settings.voltCal);
    prefs.putFloat("ical",  settings.ampCal);
    prefs.putFloat("tz",    settings.tzHours);
    prefs.end();
    Serial.println("[STORE] settings saved");
}

// ------------------------------------------------------------
double storeLoadEnergy() {
    prefs.begin("ha", false);
    double v = prefs.getDouble("kwh", 0.0);
    prefs.end();
    savedEnergy    = v;
    lastEnergySave = millis();
    return v;
}

void storeSaveEnergy(double kwh, bool force) {
    uint32_t now = millis();
    if (!force) {
        if (now - lastEnergySave < ENERGY_SAVE_MS) return;
        // Skip the write if nothing meaningful changed. NVS cells are
        // good for ~100k erases; there is no reason to burn them
        // rewriting an identical number every 15 minutes.
        if (fabs(kwh - savedEnergy) < 0.0005) { lastEnergySave = now; return; }
    }
    prefs.begin("ha", false);
    prefs.putDouble("kwh", kwh);
    prefs.end();
    savedEnergy    = kwh;
    lastEnergySave = now;
    Serial.printf("[STORE] energy saved %.3f kWh\n", kwh);
}

// ------------------------------------------------------------
uint8_t storeLoadRelays() {
#if RELAY_RESTORE_ON_BOOT
    prefs.begin("ha", false);
    uint8_t m = prefs.getUChar("rmask", 0);
    prefs.end();
    return m & 0x3F;
#else
    return 0;
#endif
}

void storeMarkRelaysDirty(uint8_t mask) {
#if RELAY_RESTORE_ON_BOOT
    pendingRelays = mask & 0x3F;
    stateDirtyAt  = millis();
    relayDirty    = true;
#else
    (void)mask;
#endif
}

uint8_t storeLoadFan() {
#if FAN_RESTORE_ON_BOOT
    prefs.begin("ha", false);
    uint8_t f = prefs.getUChar("fan", 0);
    prefs.end();
    return f > 3 ? 0 : f;
#else
    return 0;
#endif
}

void storeMarkFanDirty(uint8_t speed) {
#if FAN_RESTORE_ON_BOOT
    pendingFan   = speed > 3 ? 0 : speed;
    stateDirtyAt = millis();
    fanDirty     = true;
#else
    (void)speed;
#endif
}

void storeStateTick() {
    if (!relayDirty && !fanDirty) return;
    if (millis() - stateDirtyAt < RELAY_SAVE_MS) return;

    prefs.begin("ha", false);
    if (relayDirty) { prefs.putUChar("rmask", pendingRelays); relayDirty = false; }
    if (fanDirty)   { prefs.putUChar("fan",   pendingFan);    fanDirty   = false; }
    prefs.end();
}

// ------------------------------------------------------------
bool storeLoadWifi(String &ssid, String &pass) {
    prefs.begin("wifi", false);
    ssid = prefs.getString("ssid", "");
    pass = prefs.getString("pass", "");
    prefs.end();
    return ssid.length() > 0;
}

void storeSaveWifi(const String &ssid, const String &pass) {
    prefs.begin("wifi", false);
    prefs.putString("ssid", ssid);
    prefs.putString("pass", pass);
    prefs.end();
    Serial.printf("[STORE] wifi saved: %s\n", ssid.c_str());
}

void storeClearWifi() {
    prefs.begin("wifi", false);
    prefs.clear();
    prefs.end();
    Serial.println("[STORE] wifi cleared");
}
