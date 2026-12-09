#pragma once

// Copy this file to include/location_config.h and set your home location.
// include/location_config.h is git-ignored.

constexpr const char* LOCATION_NAME       = "ZUERICH";  // ASCII-safe for 5x7 font
constexpr double      LOCATION_LAT        = 47.271392;
constexpr double      LOCATION_LON        = 8.66069;

// MeteoSwiss ICON-CH2 (2 km grid, 5-day horizon) via Open-Meteo
constexpr const char* OPEN_METEO_MODEL    = "meteoswiss_icon_ch2";
constexpr const char* OPEN_METEO_TIMEZONE = "Europe%2FZurich";
