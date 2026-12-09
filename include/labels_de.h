#pragma once

// German on-screen UI labels.
// Keep ASCII-safe for default Adafruit_GFX 5x7 font (use ae/oe/ue instead of umlauts).

// Status / System
constexpr const char* LABEL_WIFI_CONNECT  = "WLAN...";
constexpr const char* LABEL_WEATHER_LOAD  = "WETTER...";
constexpr const char* LABEL_NO_WIFI       = "KEIN WLAN";
constexpr const char* LABEL_NO_DATA       = "KEINE DAT.";

// View 0: Home (Kleider-Check)
constexpr const char* LABEL_MORNING       = "VM";  // Vormittag 07:30-12:00
constexpr const char* LABEL_AFTERNOON     = "NM";  // Nachmittag 13:30-17:30

// View 1: Day Timeline (Tagesverlauf)
constexpr const char* LABEL_DAY_TITLE     = "HEUTE";
constexpr const char* LABEL_HOUR_08       = "08h";
constexpr const char* LABEL_HOUR_13       = "13h";
constexpr const char* LABEL_HOUR_18       = "18h";

// View 2: 4-Day Trend (4-Tage-Vorschau)
constexpr const char* LABEL_TREND_TITLE   = "4 TAGE";
constexpr const char* WEEKDAY_LABELS[7]   = {"MO", "DI", "MI", "DO", "FR", "SA", "SO"};
