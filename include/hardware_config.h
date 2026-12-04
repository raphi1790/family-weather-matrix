#pragma once

#include <stdint.h>

// ============================================================================
// Display Geometry & Power Safety
// ============================================================================
// Waveshare 64x64 P3 RGB LED Matrix Panel (HUB75)
constexpr uint16_t PANEL_RES_X = 64;
constexpr uint16_t PANEL_RES_Y = 64;
constexpr uint16_t PANEL_CHAIN = 1;

// Cap brightness at ~20% (50/255) to stay within 5V supply current limits
// and keep bare LEDs comfortable without a diffuser.
constexpr uint8_t DEFAULT_BRIGHTNESS = 50;
constexpr uint8_t MAX_BRIGHTNESS = 50;

// ============================================================================
// HUB75 Pin Mapping (Panel JIN -> ESP32-S3)
// ============================================================================
// NOTE: On this Waveshare 64x64 panel revision, JIN has NO D pin (tied to GND),
// while E IS present. PIN_D is intentionally -1 and IO13 is left unconnected.
constexpr int8_t PIN_R1  = 4;
constexpr int8_t PIN_G1  = 5;
constexpr int8_t PIN_B1  = 6;
constexpr int8_t PIN_R2  = 7;
constexpr int8_t PIN_G2  = 15;
constexpr int8_t PIN_B2  = 16;

constexpr int8_t PIN_A   = 10;
constexpr int8_t PIN_B   = 11;
constexpr int8_t PIN_C   = 12;
constexpr int8_t PIN_D   = 13; 
constexpr int8_t PIN_E   = 14;

constexpr int8_t PIN_CLK = 17;
constexpr int8_t PIN_LAT = 18;
constexpr int8_t PIN_OE  = 21;

// ============================================================================
// KY-040 Rotary Encoder (Powered from 3.3V)
// ============================================================================
constexpr int8_t PIN_ENC_CLK = 1;
constexpr int8_t PIN_ENC_DT  = 2;
constexpr int8_t PIN_ENC_SW  = 42;

// ============================================================================
// Reserved I2C Pins (Future Local Pressure Sensor)
// ============================================================================
constexpr int8_t PIN_I2C_SDA = 8;
constexpr int8_t PIN_I2C_SCL = 9;

// ============================================================================
// Shelly BLU H&T (BTHome v2)
// ============================================================================
constexpr uint16_t BTHOME_SERVICE_UUID = 0xFCD2;
constexpr uint32_t BLE_SCAN_DURATION_SEC = 10;
