#include <assert.h>
#include <math.h>
#include <stdio.h>

#include "bthome_v2.h"

static bool approx(float a, float b) {
    return fabsf(a - b) < 0.005f;
}

int main() {
    // 1. Typical Shelly BLU H&T packet with button event (0x3A) and 0.1 C temp (0x45) + 1% hum (0x2E)
    // DeviceInfo=0x44 (v2, trigger-based, unencrypted), PID=7, Bat=98%, Hum=54%, Btn=1, Temp=21.5C (0x00D7)
    const uint8_t shellyBtn[] = {0x44, 0x00, 0x07, 0x01, 0x62, 0x2E, 0x36, 0x3A, 0x01, 0x45, 0xD7, 0x00};
    ShellyReading r{};
    assert(parseBTHomeV2(shellyBtn, sizeof(shellyBtn), r));
    assert(r.valid && r.hasBattery && r.hasHumidity && r.hasTemp);
    assert(r.batteryPct == 98);
    assert(approx(r.humidityPct, 54.0f));
    assert(approx(r.tempC, 21.5f));

    // 2. Negative winter temperature with 0.01 C resolution (0x02) and 0.01% humidity (0x03)
    // Temp = -3.45 C -> -345 = 0xFEA7 (LE: A7 FE), Hum = 81.25% -> 8125 = 0x1FBD (LE: BD 1F)
    const uint8_t winter[] = {0x40, 0x01, 0x55, 0x02, 0xA7, 0xFE, 0x03, 0xBD, 0x1F};
    assert(parseBTHomeV2(winter, sizeof(winter), r));
    assert(r.batteryPct == 85);
    assert(approx(r.tempC, -3.45f));
    assert(approx(r.humidityPct, 81.25f));

    // 3. Reject encrypted payload (bit 0 set)
    const uint8_t encrypted[] = {0x41, 0x01, 0x64};
    assert(!parseBTHomeV2(encrypted, sizeof(encrypted), r));

    // 4. Reject truncated payload
    const uint8_t truncated[] = {0x40, 0x02, 0xD7};
    assert(!parseBTHomeV2(truncated, sizeof(truncated), r));

    puts("test_bthome_v2: PASS");
    return 0;
}
