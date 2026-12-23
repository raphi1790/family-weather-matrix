#include <assert.h>
#include <stdio.h>

#include "weather_model.h"

int main() {
    // < 8 C -> Beanie + WinterCoat
    WindowForecast cold{true, 7.9f, 11.0f, 10, 0.0f, 3};
    ClothingAdvice a = recommendClothing(cold);
    assert(a.head == Headwear::Beanie);
    assert(a.body == Outerwear::WinterCoat);
    assert(!a.rainGear);

    // 8..15.9 C -> Cap (even when cloudy/rainy) + Jacket
    WindowForecast cool{true, 8.0f, 12.0f, 50, 0.5f, 61};
    a = recommendClothing(cool);
    assert(a.head == Headwear::SunHat);
    assert(a.body == Outerwear::Jacket);
    assert(a.rainGear);

    WindowForecast coolUpper{true, 15.9f, 18.0f, 0, 0.0f, 3};
    a = recommendClothing(coolUpper);
    assert(a.head == Headwear::SunHat);
    assert(a.body == Outerwear::Jacket);
    assert(!a.rainGear);

    // 16..19.9 C -> Cap + Hoodie
    WindowForecast mild{true, 16.0f, 19.0f, 20, 0.0f, 2};
    a = recommendClothing(mild);
    assert(a.head == Headwear::SunHat);
    assert(a.body == Outerwear::Hoodie);
    assert(!a.rainGear);

    // >= 20 C -> Cap + TShirt
    WindowForecast warm{true, 20.0f, 26.0f, 0, 0.0f, 0};
    a = recommendClothing(warm);
    assert(a.head == Headwear::SunHat);
    assert(a.body == Outerwear::TShirt);
    assert(!a.rainGear);

    // 3-day array size (tomorrow .. +3 days)
    WeatherData wd{};
    assert(sizeof(wd.daily) / sizeof(wd.daily[0]) == 3);

    // ISO date -> weekday (0=MO .. 6=SO): 2026-12-16 is Wednesday (2)
    assert(weekdayFromIsoDate("2026-12-16") == 2);
    assert(weekdayFromIsoDate("2026-12-20") == 6);
    assert(weekdayFromIsoDate("2026-12-21") == 0);

    // Malformed / truncated ISO dates must not over-read or return out-of-range
    assert(weekdayFromIsoDate(nullptr) == 0);
    assert(weekdayFromIsoDate("") == 0);
    assert(weekdayFromIsoDate("2026-") == 0);
    assert(weekdayFromIsoDate("2026-12-") == 0);
    assert(weekdayFromIsoDate("0000-01-01") == 0);

    // WMO severity ordering
    assert(wmoSeverity(95) > wmoSeverity(71));
    assert(wmoSeverity(71) > wmoSeverity(61));
    assert(wmoSeverity(61) > wmoSeverity(45));
    assert(wmoSeverity(45) > wmoSeverity(3));
    assert(wmoSeverity(3) > wmoSeverity(1));
    assert(wmoSeverity(1) > wmoSeverity(0));

    puts("test_weather_model: PASS");
    return 0;
}
