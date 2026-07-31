#include "comms.h"
#include "config.h"
#include "protocol.h"
#include "sensors.h"
#include "relays.h"
#include "rf.h"
#include "net.h"

// ============================================================
//  Builds one compact, checksummed line per second for the UNO.
//  See protocol.h for the layout, and for why every value is sent
//  as a scaled integer rather than as text like "1.45".
// ============================================================

void commsInit() {
    Serial2.begin(UART_BAUD, SERIAL_8N1, PIN_UART_RX, PIN_UART_TX);
    Serial.printf("[UART] Serial2 @ %d, TX=GPIO%d -> UNO D0\n",
                  UART_BAUD, PIN_UART_TX);
}

void commsSendFrame() {
    int hh, mm, ss;
    netGetClock(hh, mm, ss);

    // Clamp before scaling so a wild reading cannot overflow the
    // integers on the far side.
    long camp = lroundf(rd.amps * 100.0f);
    if (camp < 0) camp = 0;
    if (camp > 32000L) camp = 32000L;

    long watt = lroundf(rd.watts);
    if (watt < 0) watt = 0;
    if (watt > 32000L) watt = 32000L;

    long mwh = (long)llround(rd.energyKWh * 1000.0);
    if (mwh < 0) mwh = 0;

    long cost = (long)llround(sensorsCostRs());
    if (cost < 0) cost = 0;

    String ip = netIP();
    if (netStatus() == NET_OFFLINE) ip = "-";

    char payload[FRAME_BUF_LEN];
    int n = snprintf(payload, sizeof(payload),
        "%d|%ld|%ld|%d|%d|%d|%ld|%ld|%u|%02d|%02d|%02d|%u|%u|%u|%s",
        (int)lroundf(rd.volts),
        camp,
        watt,
        (int)lroundf(rd.pf * 100.0f),
        (int)lroundf(rd.tempC),
        (int)lroundf(rd.humidity),
        mwh,
        cost,
        (unsigned)getRelayMask(),
        hh, mm, ss,
        (unsigned)fanSpeed,
        (unsigned)netStatus(),
        (unsigned)netTimeSource(),
        ip.c_str());

    if (n <= 0 || n >= (int)sizeof(payload)) return;   // truncated: drop it

    uint8_t cs = frameChecksum(payload, (size_t)n);

    Serial2.write(FRAME_START);
    Serial2.write((const uint8_t *)payload, (size_t)n);
    Serial2.write(FRAME_SEP);
    if (cs < 0x10) Serial2.write('0');
    Serial2.print(cs, HEX);
    Serial2.write('\n');
}
