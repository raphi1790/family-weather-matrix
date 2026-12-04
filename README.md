# family-weather-matrix

ESP32-S3 based 64x64 RGB LED matrix family weather station combining local balcony telemetry (Shelly BLU H&T via BTHome v2 BLE) with weather forecasts.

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

## Phase 1: Hardware Verification

Rotate the KY-040 encoder to cycle through 3 test screens:

1. **Screen 0 (`RGB TEST`):** Outer border, R/G/B squares, title, and live encoder counter.
2. **Screen 1 (Row Alignment):** Green top half (`OBEN 0-31`), blue bottom half (`UNTEN 32`), and red diagonal to check row addressing without pin `D`.
3. **Screen 2 (`SHELLY`):** Press the encoder button to run a 5-second BTHome v2 BLE scan and display temperature, humidity, and battery (also logged over serial at `115200` baud).

## Build & Flash

```bash
# Build firmware
pio run

# Upload and open serial monitor
pio run -t upload -t monitor
```

### Secrets (Phase 2)

Copy `include/secrets.example.h` to `include/secrets.h` and enter your WiFi credentials (`include/secrets.h` is ignored by Git).
