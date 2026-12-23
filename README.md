# family-weather-matrix

ESP32-S3 based 64x64 RGB LED matrix family weather station combining live local balcony telemetry (Shelly BLU H&T ZB via passive BTHome v2 BLE) with Open-Meteo forecasts for Zurich/Meilen.

## Hardware

- **MCU:** Waveshare `ESP32-S3-DEV-KIT-N16R8-M` (16 MB Flash, 8 MB OPI PSRAM, CH343P USB-UART)
- **Display:** Waveshare 64x64 P3 RGB LED Matrix Panel (HUB75)
- **Input:** Purecrea `KY-040` rotary encoder (powered from 3.3V)
- **Outdoor Sensor:** Shelly BLU H&T ZB (unencrypted BTHome v2 BLE on Service UUID `0xFCD2`)

### Pin Mapping

| Function | Panel / Module | ESP32-S3 GPIO |
| --- | --- | --- |
| HUB75 RGB | `R1` / `G1` / `B1` | `IO4` / `IO5` / `IO6` |
| HUB75 RGB | `R2` / `G2` / `B2` | `IO7` / `IO15` / `IO16` |
| HUB75 Address | `A` / `B` / `C` / `D` / `E` | `IO10` / `IO11` / `IO12` / `IO13` / `IO14` |
| HUB75 Control | `CLK` / `LAT` / `OE` | `IO17` / `IO18` / `IO21` |
| KY-040 | `CLK` / `DT` / `SW` | `IO1` / `IO2` / `IO42` |
| Reserved I2C | `SDA` / `SCL` | `IO8` / `IO9` |

> **Power safety:** Disconnect the external red `5V` jumper to the ESP32-S3 while connected over USB-C (keep `GND` connected). Display brightness is capped at `50/255` (~20%) by default.

## Features

- **Time-sliced WiFi + BLE coexistence:** Fetches Open-Meteo + NTP over WiFi every 15 minutes, then turns WiFi completely off and runs a continuous passive BLE scan to catch every automatic 60-second Shelly BLU H&T broadcast (no button press needed).
- **3 Views (KY-040 rotate to switch, click to return Home, long-press to refresh, 30s auto-return Home):**
  1. **Home (`Kleider-Check`):** Live balcony temperature & humidity from Shelly BLU H&T (green status dot = fresh `<5 min`, hidden when stale `>=60 min`), current weather icon, and pixel clothing recommendations (head, layers, rain gear) for morning (`VM`, 08–12h) and afternoon (`NM`, 14–17h).
  2. **Day Timeline (`HEUTE`):** Current time plus `08h` / `13h` / `18h` icons, temperatures, and rain probability bars.
  3. **3-Day Trend (`3 TAGE`):** Next 3 days (tomorrow to +3 days) with German weekdays, weather icons, min/max temperatures, and daily max rain probability bars.

## Icons & Conditions

### Weather Icons (12×12 px)

Used for current weather on **Home** (with day/night detection via `is_day`) and forecasts on **HEUTE** and **3 TAGE** (always daytime). For multi-hour windows (`VM`/`NM`), the most severe code wins (`Storm > Snow > Rain > Fog > Cloudy > PartlyCloudy > Clear`).

| Icon | Weather | Condition (Open-Meteo WMO Code) |
| :---: | --- | --- |
| ![Sun](docs/icons/weather_sun.svg) | **Sun** | `0` (Clear sky) during daytime (`is_day = 1`) |
| ![Crescent Moon](docs/icons/weather_moon.svg) | **Crescent Moon** | `0` (Clear sky) at night (`is_day = 0`, Home view only) |
| ![Partly Cloudy](docs/icons/weather_partly_cloudy.svg) | **Partly Cloudy** | `1`, `2` (Mainly clear, partly cloudy) |
| ![Cloudy](docs/icons/weather_cloudy.svg) | **Cloudy** | `3` (Overcast) and fallback for unmapped codes |
| ![Fog](docs/icons/weather_fog.svg) | **Fog** | `45`, `48` (Fog, depositing rime fog) |
| ![Rain](docs/icons/weather_rain.svg) | **Rain** | `51–67` (Drizzle, rain, freezing rain) or `80–82` (Rain showers) |
| ![Snow](docs/icons/weather_snow.svg) | **Snow** | `71–77` (Snowfall, snow grains) or `85–86` (Snow showers) |
| ![Storm](docs/icons/weather_storm.svg) | **Storm** | `>= 95` (Thunderstorm, e.g. `95`, `96`, `99`) |

### Clothing Icons (11×11 px, Home `Kleider-Check`)

Each row (`VM` = 08–12h, `NM` = 14–17h) displays up to three slots based on the window's **minimum expected temperature** (`minTempC`), precipitation probability (`maxRainProb`), total rain (`totalRainMm`), and worst WMO weather category:

| Slot | Icon | Item | Condition |
| --- | :---: | --- | --- |
| **Head** | ![Beanie](docs/icons/clothing_beanie.svg) | **Beanie** | `minTempC < 8 °C` |
| **Head** | ![Cap](docs/icons/clothing_cap.svg) | **Cap** | `minTempC >= 8 °C` |
| **Body** | ![Winter Coat](docs/icons/clothing_winter_coat.svg) | **Winter Coat** | `minTempC < 8 °C` |
| **Body** | ![Jacket](docs/icons/clothing_jacket.svg) | **Jacket** | `8 °C <= minTempC < 16 °C` |
| **Body** | ![Hoodie](docs/icons/clothing_hoodie.svg) | **Hoodie** | `16 °C <= minTempC < 20 °C` |
| **Body** | ![T-Shirt](docs/icons/clothing_tshirt.svg) | **T-Shirt** | `minTempC >= 20 °C` |
| **Rain** | ![Umbrella](docs/icons/clothing_umbrella.svg) | **Umbrella** | `maxRainProb >= 40 %`, **or** `totalRainMm >= 0.3 mm`, **or** worst weather is `Rain`, `Snow`, or `Storm` (blank otherwise) |

### Status & Color Indicators

- **Shelly Status Dot (top-right on Home):** Green 2×2 pixel dot while the latest BLE reading is `< 5 min` old; no dot between `5–60 min`; temperature & humidity are hidden once stale (`>= 60 min`).
- **Temperature Colors:** Blue (`< 4 °C`), Cyan (`4 to < 12 °C`), Green (`12 to < 20 °C`), Orange (`20 to < 26 °C`), Red (`>= 26 °C`).
- **Rain Probability Bar (`HEUTE` & `3 TAGE`):** Cyan fill scaled `0–100 %`; percentage label on `HEUTE` highlights in cyan at `>= 40 %`.

## Setup, Build & Flash

1. Copy `include/secrets.example.h` to `include/secrets.h` and enter your WiFi credentials (`include/secrets.h` is ignored by Git).
2. Copy `include/location_config.example.h` to `include/location_config.h` and set your home coordinates (uses MeteoSwiss `ICON-CH2` via Open-Meteo; `include/location_config.h` is ignored by Git).
3. Build and upload:

```bash
pio run -t upload --upload-port /dev/cu.usbmodem5B901748101
pio device monitor --port /dev/cu.usbmodem5B901748101 --baud 115200
```

## Host Unit Checks

```bash
c++ -std=c++17 -Wall -Wextra -Iinclude test/test_bthome_v2.cpp -o /tmp/test_bthome_v2 && /tmp/test_bthome_v2
c++ -std=c++17 -Wall -Wextra -Iinclude test/test_weather_model.cpp -o /tmp/test_weather_model && /tmp/test_weather_model
```
