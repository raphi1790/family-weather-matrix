#pragma once

// German on-screen UI labels.
// Keep ASCII-safe for default Adafruit_GFX 5x7 font (use ae/oe/ue instead of umlauts).

// Phase 1: Hardware Verification
constexpr const char* LABEL_RGB_TEST     = "RGB TEST";
constexpr const char* LABEL_ENC_PREFIX   = "ENC:";
constexpr const char* LABEL_TOP_HALF     = "OBEN 0-31";
constexpr const char* LABEL_BOTTOM_HALF  = "UNTEN 32";
constexpr const char* LABEL_BLE_TITLE    = "SHELLY";
constexpr const char* LABEL_BLE_PRESS    = "DRUECKEN";
constexpr const char* LABEL_BLE_SCANNING = "SCANT...";
constexpr const char* LABEL_BLE_NONE     = "KEIN SIGN.";
constexpr const char* LABEL_BLE_TEMP     = "T:";
constexpr const char* LABEL_BLE_HUM      = "F:";
constexpr const char* LABEL_BLE_BAT      = "B:";
