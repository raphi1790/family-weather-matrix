#pragma once

#include <Adafruit_GFX.h>
#include <stdint.h>

#include "weather_model.h"

namespace ui {

constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

constexpr uint16_t COL_WHITE      = rgb565(255, 255, 255);
constexpr uint16_t COL_LIGHT_GRAY = rgb565(210, 210, 210);
constexpr uint16_t COL_GRAY       = rgb565(130, 130, 130);
constexpr uint16_t COL_MID_GRAY   = rgb565(120, 120, 120);
constexpr uint16_t COL_DARK_GRAY  = rgb565(45, 45, 45);
constexpr uint16_t COL_YELLOW     = rgb565(255, 210, 0);
constexpr uint16_t COL_ORANGE     = rgb565(255, 130, 20);
constexpr uint16_t COL_RED        = rgb565(255, 55, 55);
constexpr uint16_t COL_CYAN       = rgb565(40, 210, 255);
constexpr uint16_t COL_BLUE       = rgb565(50, 120, 255);
constexpr uint16_t COL_NAVY       = rgb565(20, 55, 150);
constexpr uint16_t COL_GREEN      = rgb565(50, 220, 90);
constexpr uint16_t COL_CLOUD      = rgb565(180, 190, 205);
constexpr uint16_t COL_CLOUD_DK   = rgb565(110, 120, 135);
constexpr uint16_t COL_PURPLE     = rgb565(175, 95, 255);
constexpr uint16_t COL_LAVENDER   = rgb565(220, 175, 255);

inline uint16_t tempColor(float tempC) {
    if (tempC < 4.0f) return COL_BLUE;
    if (tempC < 12.0f) return COL_CYAN;
    if (tempC < 20.0f) return COL_GREEN;
    if (tempC < 26.0f) return COL_ORANGE;
    return COL_RED;
}

// ============================================================================
// 12x12 Weather Icons (drawn inside [x..x+11, y..y+11])
// ============================================================================
inline void drawCloud12(Adafruit_GFX& g, int16_t x, int16_t y, uint16_t col) {
    g.fillRect(x + 2, y + 5, 8, 4, col);
    g.fillRect(x + 1, y + 6, 10, 3, col);
    g.fillRect(x + 4, y + 3, 4, 2, col);
    g.fillRect(x + 3, y + 4, 6, 1, col);
}

inline void drawWeatherIcon12(Adafruit_GFX& g, int16_t x, int16_t y, uint8_t wmoCode, bool isDay = true) {
    const WeatherKind kind = weatherKindFromWmo(wmoCode);
    switch (kind) {
        case WeatherKind::Clear:
            if (isDay) {
                g.fillCircle(x + 6, y + 6, 3, COL_YELLOW);
                g.drawPixel(x + 6, y + 1, COL_ORANGE);
                g.drawPixel(x + 6, y + 11, COL_ORANGE);
                g.drawPixel(x + 1, y + 6, COL_ORANGE);
                g.drawPixel(x + 11, y + 6, COL_ORANGE);
                g.drawPixel(x + 2, y + 2, COL_YELLOW);
                g.drawPixel(x + 10, y + 2, COL_YELLOW);
                g.drawPixel(x + 2, y + 10, COL_YELLOW);
                g.drawPixel(x + 10, y + 10, COL_YELLOW);
            } else {
                // Crescent moon
                g.fillCircle(x + 6, y + 6, 4, COL_YELLOW);
                g.fillCircle(x + 8, y + 5, 3, 0);
            }
            break;

        case WeatherKind::PartlyCloudy:
            g.fillCircle(x + 4, y + 4, 2, COL_YELLOW);
            g.drawPixel(x + 4, y + 1, COL_ORANGE);
            g.drawPixel(x + 1, y + 4, COL_ORANGE);
            g.drawPixel(x + 2, y + 2, COL_ORANGE);
            drawCloud12(g, x + 1, y + 2, COL_CLOUD);
            break;

        case WeatherKind::Cloudy:
            drawCloud12(g, x, y + 1, COL_CLOUD);
            break;

        case WeatherKind::Fog:
            g.drawFastHLine(x + 1, y + 3, 10, COL_CLOUD);
            g.drawFastHLine(x + 2, y + 5, 9, COL_GRAY);
            g.drawFastHLine(x + 1, y + 7, 10, COL_CLOUD);
            g.drawFastHLine(x + 2, y + 9, 8, COL_GRAY);
            break;

        case WeatherKind::Rain:
            drawCloud12(g, x, y - 1, COL_CLOUD_DK);
            g.drawLine(x + 3, y + 9, x + 2, y + 11, COL_CYAN);
            g.drawLine(x + 6, y + 9, x + 5, y + 11, COL_BLUE);
            g.drawLine(x + 9, y + 9, x + 8, y + 11, COL_CYAN);
            break;

        case WeatherKind::Snow:
            drawCloud12(g, x, y - 1, COL_CLOUD);
            g.drawPixel(x + 3, y + 9, COL_WHITE);
            g.drawPixel(x + 6, y + 10, COL_CYAN);
            g.drawPixel(x + 9, y + 9, COL_WHITE);
            g.drawPixel(x + 4, y + 11, COL_CYAN);
            g.drawPixel(x + 8, y + 11, COL_WHITE);
            break;

        case WeatherKind::Storm:
            drawCloud12(g, x, y - 1, COL_CLOUD_DK);
            // Lightning bolt
            g.drawPixel(x + 6, y + 8, COL_YELLOW);
            g.drawPixel(x + 5, y + 9, COL_YELLOW);
            g.drawPixel(x + 6, y + 9, COL_YELLOW);
            g.drawPixel(x + 7, y + 10, COL_YELLOW);
            g.drawPixel(x + 6, y + 11, COL_ORANGE);
            g.drawPixel(x + 3, y + 10, COL_CYAN);
            g.drawPixel(x + 9, y + 10, COL_CYAN);
            break;
    }
}

// ============================================================================
// 11x11 Clothing Icons (drawn inside [x..x+10, y..y+10])
// ============================================================================
inline void drawHeadwear11(Adafruit_GFX& g, int16_t x, int16_t y, Headwear h) {
    if (h == Headwear::Beanie) {
        // Pom-pom
        g.fillRect(x + 4, y + 1, 3, 2, COL_WHITE);
        // Knit dome
        g.fillRect(x + 3, y + 3, 5, 2, COL_RED);
        g.fillRect(x + 2, y + 5, 7, 3, COL_RED);
        // Folded brim
        g.fillRect(x + 1, y + 8, 9, 2, COL_ORANGE);
    } else if (h == Headwear::SunHat) {
        // Trucker cap (side profile: cyan back, white front panel, flat blue visor)
        g.drawPixel(x + 3, y + 2, COL_WHITE);
        g.drawFastHLine(x + 2, y + 3, 2, COL_CYAN);
        g.drawFastHLine(x + 4, y + 3, 2, COL_WHITE);
        g.fillRect(x + 1, y + 4, 3, 3, COL_CYAN);
        g.fillRect(x + 4, y + 4, 3, 3, COL_WHITE);
        g.drawFastHLine(x + 1, y + 7, 10, COL_BLUE);
    }
    // Headwear::None -> leave slot blank
}

inline void drawOuterwear11(Adafruit_GFX& g, int16_t x, int16_t y, Outerwear o) {
    switch (o) {
        case Outerwear::WinterCoat:
            // Blue quilted puffer coat with white fur collar, cuffs & cyan zipper
            g.drawFastHLine(x + 3, y + 0, 5, COL_WHITE);
            g.fillRect(x + 2, y + 1, 2, 1, COL_WHITE);
            g.fillRect(x + 7, y + 1, 2, 1, COL_WHITE);
            g.fillRect(x + 4, y + 1, 3, 1, COL_BLUE);
            g.drawFastHLine(x + 1, y + 2, 9, COL_BLUE);
            g.drawFastHLine(x + 0, y + 3, 11, COL_BLUE);
            // Sleeves separated from torso by 1px gap
            g.fillRect(x + 0, y + 4, 2, 4, COL_BLUE);
            g.fillRect(x + 9, y + 4, 2, 4, COL_BLUE);
            g.drawFastHLine(x + 0, y + 8, 2, COL_WHITE);  // Cuffs
            g.drawFastHLine(x + 9, y + 8, 2, COL_WHITE);
            // Quilted torso
            g.fillRect(x + 3, y + 4, 5, 7, COL_BLUE);
            g.drawFastHLine(x + 3, y + 4, 5, COL_NAVY);
            g.drawFastHLine(x + 3, y + 6, 5, COL_NAVY);
            g.drawFastHLine(x + 3, y + 8, 5, COL_NAVY);
            g.drawFastVLine(x + 5, y + 1, 10, COL_CYAN);  // Zipper
            break;

        case Outerwear::Jacket:
            // Open green mid-weight jacket over white shirt
            g.drawPixel(x + 3, y + 1, COL_GREEN);
            g.drawPixel(x + 7, y + 1, COL_GREEN);
            g.drawFastHLine(x + 2, y + 2, 2, COL_GREEN);
            g.drawFastHLine(x + 7, y + 2, 2, COL_GREEN);
            g.drawFastHLine(x + 4, y + 2, 3, COL_WHITE);
            g.drawFastHLine(x + 1, y + 3, 9, COL_GREEN);
            g.drawFastHLine(x + 0, y + 4, 11, COL_GREEN);
            g.fillRect(x + 0, y + 5, 2, 4, COL_GREEN);
            g.fillRect(x + 9, y + 5, 2, 4, COL_GREEN);
            g.fillRect(x + 3, y + 5, 5, 5, COL_GREEN);
            g.drawFastVLine(x + 5, y + 3, 7, COL_WHITE);
            break;

        case Outerwear::Hoodie:
            // Purple pullover hoodie with hollow hood, drawstrings & kangaroo pocket
            g.drawFastHLine(x + 3, y + 0, 5, COL_PURPLE);
            g.drawPixel(x + 3, y + 1, COL_PURPLE);
            g.drawPixel(x + 7, y + 1, COL_PURPLE);
            g.drawFastHLine(x + 2, y + 2, 7, COL_PURPLE);
            g.drawFastHLine(x + 1, y + 3, 9, COL_PURPLE);
            g.drawFastHLine(x + 0, y + 4, 11, COL_PURPLE);
            g.fillRect(x + 0, y + 5, 2, 4, COL_PURPLE);
            g.fillRect(x + 9, y + 5, 2, 4, COL_PURPLE);
            g.fillRect(x + 3, y + 5, 5, 5, COL_PURPLE);
            g.drawFastVLine(x + 4, y + 3, 2, COL_WHITE);     // Drawstring L
            g.drawFastVLine(x + 6, y + 3, 2, COL_WHITE);     // Drawstring R
            g.drawFastHLine(x + 4, y + 7, 3, COL_LAVENDER);  // Pocket
            g.drawFastHLine(x + 3, y + 8, 5, COL_LAVENDER);
            break;

        case Outerwear::TShirt:
            // Short-sleeve orange T-shirt with U-neckline
            g.drawFastHLine(x + 2, y + 2, 2, COL_ORANGE);
            g.drawFastHLine(x + 7, y + 2, 2, COL_ORANGE);
            g.drawFastHLine(x + 1, y + 3, 4, COL_ORANGE);
            g.drawFastHLine(x + 6, y + 3, 4, COL_ORANGE);
            g.drawFastHLine(x + 0, y + 4, 11, COL_ORANGE);
            g.drawFastHLine(x + 0, y + 5, 2, COL_ORANGE);    // Short sleeve L
            g.drawFastHLine(x + 9, y + 5, 2, COL_ORANGE);    // Short sleeve R
            g.fillRect(x + 3, y + 5, 5, 5, COL_ORANGE);
            break;
    }
}

inline void drawRainGear11(Adafruit_GFX& g, int16_t x, int16_t y, bool needed) {
    if (!needed) {
        return;  // Leave slot blank when no rain gear needed
    }
    // Umbrella icon (clear & recognizable at 11x11)
    g.drawFastHLine(x + 3, y + 2, 5, COL_CYAN);
    g.drawFastHLine(x + 2, y + 3, 7, COL_CYAN);
    g.drawFastHLine(x + 1, y + 4, 9, COL_BLUE);
    g.drawFastHLine(x + 1, y + 5, 9, COL_BLUE);
    g.drawFastVLine(x + 5, y + 1, 8, COL_WHITE);  // Handle shaft
    g.drawPixel(x + 4, y + 9, COL_WHITE);        // Hook
    g.drawPixel(x + 3, y + 8, COL_WHITE);
}

}  // namespace ui
