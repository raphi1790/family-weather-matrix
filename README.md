# family-weather-matrix

ESP32-S3 based 64x64 RGB LED matrix family weather station combining live local balcony telemetry (Shelly BLU H&T ZB via passive BTHome v2 BLE) with Open-Meteo forecasts for Zurich/Meilen.

## Hardware

- **MCU:** Waveshare `ESP32-S3-DEV-KIT-N16R8-M` (16 MB Flash, 8 MB OPI PSRAM, CH343P USB-UART)
- **Display:** Waveshare 64x64 P3 RGB LED Matrix Panel (HUB75)
  - *Panel quirk:* The `JIN` connector on this revision omits pin `D` (tied to `GND`) while keeping `E`. `PIN_D = -1` and `IO13` is unconnected.
- **Input:** Purecrea `KY-040` rotary encoder (powered from 3.3V)
- **Outdoor Sensor:** Shelly BLU H&T ZB (unencrypted BTHome v2 BLE on Service UUID `0xFCD2`)

### Pin Mapping

| Function | Panel / Module | ESP32-S3 GPIO |
| --- | --- | --- |
| HUB75 RGB | `R1` / `G1` / `B1` | `IO4` / `IO5` / `IO6` |
| HUB75 RGB | `R2` / `G2` / `B2` | `IO7` / `IO15` / `IO16` |
| HUB75 Address | `A` / `B` / `C` / `D` / `E` | `IO10` / `IO11` / `IO12` / `-1` (NC) / `IO14` |
| HUB75 Control | `CLK` / `LAT` / `OE` | `IO17` / `IO18` / `IO21` |
| KY-040 | `CLK` / `DT` / `SW` | `IO1` / `IO2` / `IO42` |
| Reserved I2C | `SDA` / `SCL` | `IO8` / `IO9` |

> **Power safety:** Disconnect the external red `5V` jumper to the ESP32-S3 while connected over USB-C (keep `GND` connected). Display brightness is capped at `50/255` (~20%) by default.

## Features

- **Time-sliced WiFi + BLE coexistence:** Fetches Open-Meteo + NTP over WiFi every 15 minutes, then turns WiFi completely off and runs a continuous passive BLE scan to catch every automatic 60-second Shelly BLU H&T broadcast (no button press needed).
- **3 Views (KY-040 rotate to switch, click to return Home, long-press to refresh, 30s auto-return Home):**
  1. **Home (`Kleider-Check`):** Live balcony temperature (green status dot = fresh Shelly reading, gray = Open-Meteo fallback), current weather icon, and pixel clothing recommendations (head, layers, rain gear) for morning (`VM`, 08–12h) and afternoon (`NM`, 14–17h).
  2. **Day Timeline (`HEUTE`):** `08h` / `13h` / `18h` icons, temperatures, and rain probability bars.
  3. **4-Day Trend (`4 TAGE`):** 4 columns with German weekdays, weather icons, min/max temperatures, and sea-level pressure (hPa).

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
