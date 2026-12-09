#pragma once

#include <stdint.h>

enum class WeatherKind : uint8_t {
    Clear = 0,
    PartlyCloudy,
    Cloudy,
    Fog,
    Rain,
    Snow,
    Storm,
};

enum class Headwear : uint8_t {
    None = 0,
    Beanie,
    SunHat,
};

enum class Outerwear : uint8_t {
    WinterCoat = 0,
    Jacket,
    Hoodie,
    TShirt,
};

struct ClothingAdvice {
    Headwear head = Headwear::None;
    Outerwear body = Outerwear::Jacket;
    bool rainGear = false;
};

struct WindowForecast {
    bool valid = false;
    float minTempC = 0.0f;
    float maxTempC = 0.0f;
    uint8_t maxRainProb = 0;
    float totalRainMm = 0.0f;
    uint8_t worstWmoCode = 0;
};

struct TimelineSlot {
    bool valid = false;
    float tempC = 0.0f;
    uint8_t rainProb = 0;
    uint8_t wmoCode = 0;
};

struct DailySlot {
    bool valid = false;
    uint8_t weekdayIdx = 0;  // 0 = MO .. 6 = SO
    uint8_t wmoCode = 0;
    float minTempC = 0.0f;
    float maxTempC = 0.0f;
};

struct WeatherData {
    bool valid = false;
    float currentTempC = 0.0f;
    float pressureMslHpa = 0.0f;
    uint8_t currentWmoCode = 0;
    bool isDay = true;

    WindowForecast morning;    // 07:30-12:00 (hours 08..12)
    WindowForecast afternoon;  // 13:30-17:30 (hours 14..17)
    TimelineSlot timeline[3];  // 08h, 13h, 18h
    DailySlot daily[4];        // Today + next 3 days
};

// Map Open-Meteo WMO weather interpretation code to display icon category.
inline WeatherKind weatherKindFromWmo(uint8_t wmo) {
    if (wmo == 0) return WeatherKind::Clear;
    if (wmo == 1 || wmo == 2) return WeatherKind::PartlyCloudy;
    if (wmo == 3) return WeatherKind::Cloudy;
    if (wmo == 45 || wmo == 48) return WeatherKind::Fog;
    if ((wmo >= 51 && wmo <= 67) || (wmo >= 80 && wmo <= 82)) return WeatherKind::Rain;
    if ((wmo >= 71 && wmo <= 77) || wmo == 85 || wmo == 86) return WeatherKind::Snow;
    if (wmo >= 95) return WeatherKind::Storm;
    return WeatherKind::Cloudy;
}

// Compute severity rank so a multi-hour window picks its most impactful weather icon.
inline uint8_t wmoSeverity(uint8_t wmo) {
    switch (weatherKindFromWmo(wmo)) {
        case WeatherKind::Storm:        return 6;
        case WeatherKind::Snow:         return 5;
        case WeatherKind::Rain:         return 4;
        case WeatherKind::Fog:          return 3;
        case WeatherKind::Cloudy:       return 2;
        case WeatherKind::PartlyCloudy: return 1;
        case WeatherKind::Clear:        return 0;
    }
    return 0;
}

// Family clothing recommendation for a time window (uses window min temp to dress safely).
inline ClothingAdvice recommendClothing(const WindowForecast& w) {
    ClothingAdvice a;
    const WeatherKind kind = weatherKindFromWmo(w.worstWmoCode);

    // Body layers based on minimum expected temperature in the window
    if (w.minTempC < 6.0f) {
        a.body = Outerwear::WinterCoat;
    } else if (w.minTempC < 14.0f) {
        a.body = Outerwear::Jacket;
    } else if (w.minTempC < 20.0f) {
        a.body = Outerwear::Hoodie;
    } else {
        a.body = Outerwear::TShirt;
    }

    // Headwear
    if (w.minTempC < 6.0f) {
        a.head = Headwear::Beanie;
    } else if (w.maxTempC >= 20.0f &&
               (kind == WeatherKind::Clear || kind == WeatherKind::PartlyCloudy)) {
        a.head = Headwear::SunHat;
    } else {
        a.head = Headwear::None;
    }

    // Rain / snow protection
    a.rainGear = (w.maxRainProb >= 40) || (w.totalRainMm >= 0.3f) ||
                 (kind == WeatherKind::Rain) || (kind == WeatherKind::Snow) ||
                 (kind == WeatherKind::Storm);
    return a;
}

// Parse "YYYY-MM-DD" and return weekday index 0=Monday .. 6=Sunday (Sakamoto's algorithm).
inline uint8_t weekdayFromIsoDate(const char* isoDate) {
    if (!isoDate) return 0;
    int y = 0, m = 0, d = 0;
    for (int i = 0; i < 4; ++i) {
        if (isoDate[i] < '0' || isoDate[i] > '9') return 0;
        y = y * 10 + (isoDate[i] - '0');
    }
    if (isoDate[4] != '-' || isoDate[7] != '-') return 0;
    for (int i = 5; i < 7; ++i) {
        if (isoDate[i] < '0' || isoDate[i] > '9') return 0;
        m = m * 10 + (isoDate[i] - '0');
    }
    for (int i = 8; i < 10; ++i) {
        if (isoDate[i] < '0' || isoDate[i] > '9') return 0;
        d = d * 10 + (isoDate[i] - '0');
    }
    if (m < 1 || m > 12 || d < 1 || d > 31) return 0;

    static constexpr int t[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (m < 3) y -= 1;
    const int sun0 = (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7;
    return static_cast<uint8_t>((sun0 + 6) % 7);  // Convert 0=Sun -> 0=Mon..6=Sun
}
