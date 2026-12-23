#pragma once

#include <stddef.h>
#include <stdint.h>

struct ShellyReading {
    bool valid = false;
    bool hasTemp = false;
    bool hasHumidity = false;
    bool hasBattery = false;
    float tempC = 0.0f;
    float humidityPct = 0.0f;
    uint8_t batteryPct = 0;
    int rssi = 0;
    char address[18] = {};
};

// Parse an unencrypted BTHome v2 service-data payload (UUID 0xFCD2).
// Returns true if at least one of temperature, humidity, or battery was decoded.
inline bool parseBTHomeV2(const uint8_t* data, size_t len, ShellyReading& out) {
    if (!data || len < 2) {
        return false;
    }

    const uint8_t deviceInfo = data[0];
    const uint8_t version = (deviceInfo >> 5) & 0x07;
    const bool encrypted = (deviceInfo & 0x01) != 0;

    if (version != 2 || encrypted) {
        return false;
    }

    ShellyReading parsed;
    size_t i = 1;
    while (i < len) {
        const uint8_t objId = data[i++];
        switch (objId) {
            case 0x00:  // Packet ID (uint8)
            case 0x3A:  // Button event (uint8)
                if (i + 1 > len) return false;
                i += 1;
                break;

            case 0x01:  // Battery (uint8, 1%)
                if (i + 1 > len) return false;
                parsed.batteryPct = data[i];
                parsed.hasBattery = true;
                i += 1;
                break;

            case 0x02:  // Temperature (sint16 LE, 0.01 C)
                if (i + 2 > len) return false;
                parsed.tempC = static_cast<int16_t>(
                                   static_cast<uint16_t>(data[i]) |
                                   (static_cast<uint16_t>(data[i + 1]) << 8)) * 0.01f;
                parsed.hasTemp = true;
                i += 2;
                break;

            case 0x03:  // Humidity (uint16 LE, 0.01 %)
                if (i + 2 > len) return false;
                parsed.humidityPct = static_cast<uint16_t>(
                                         static_cast<uint16_t>(data[i]) |
                                         (static_cast<uint16_t>(data[i + 1]) << 8)) * 0.01f;
                parsed.hasHumidity = true;
                i += 2;
                break;

            case 0x04:  // Pressure (uint24 LE)
            case 0x05:  // Illuminance (uint24 LE)
                if (i + 3 > len) return false;
                i += 3;
                break;

            case 0x2E:  // Humidity (uint8, 1 %)
                if (i + 1 > len) return false;
                parsed.humidityPct = static_cast<float>(data[i]);
                parsed.hasHumidity = true;
                i += 1;
                break;

            case 0x45:  // Temperature (sint16 LE, 0.1 C)
                if (i + 2 > len) return false;
                parsed.tempC = static_cast<int16_t>(
                                   static_cast<uint16_t>(data[i]) |
                                   (static_cast<uint16_t>(data[i + 1]) << 8)) * 0.1f;
                parsed.hasTemp = true;
                i += 2;
                break;

            default:
                // Unknown object ID length; stop safely without reading past bounds.
                i = len;
                break;
        }
    }

    if (!parsed.hasTemp && !parsed.hasHumidity && !parsed.hasBattery) {
        return false;
    }
    parsed.valid = true;
    out = parsed;
    return true;
}
