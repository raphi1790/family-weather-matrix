#include <Arduino.h>
#include <ArduinoJson.h>
#include <BLE.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <math.h>
#include <time.h>

#include "bthome_v2.h"
#include "hardware_config.h"
#include "labels_de.h"
#include "pixel_icons.h"
#include "weather_model.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#include "secrets.example.h"
#define USING_EXAMPLE_SECRETS 1
#endif

#if __has_include("location_config.h")
#include "location_config.h"
#else
#include "location_config.example.h"
#define USING_EXAMPLE_LOCATION 1
#endif

namespace {

constexpr uint8_t NUM_VIEWS = 3;
constexpr int8_t ENC_STEPS_PER_DETENT = 4;
constexpr uint32_t BUTTON_DEBOUNCE_MS = 40;
constexpr uint32_t LONG_PRESS_MS = 1500;
constexpr uint32_t AUTO_HOME_TIMEOUT_MS = 30000;
constexpr uint32_t WEATHER_REFRESH_OK_MS = 15UL * 60UL * 1000UL;
constexpr uint32_t WEATHER_REFRESH_RETRY_MS = 2UL * 60UL * 1000UL;
constexpr uint32_t SHELLY_FRESH_MS = 15UL * 60UL * 1000UL;
constexpr uint32_t SHELLY_STALE_MS = 60UL * 60UL * 1000UL;
constexpr uint32_t WIFI_CONNECT_TIMEOUT_MS = 15000;

constexpr const char* TZ_ZURICH = "CET-1CEST,M3.5.0,M10.5.0/3";

void buildOpenMeteoUrl(char* buf, size_t len) {
    snprintf(
        buf, len,
        "https://api.open-meteo.com/v1/forecast?"
        "latitude=%.4f&longitude=%.4f&models=%s&timezone=%s&forecast_days=4"
        "&current=temperature_2m,weather_code,pressure_msl,is_day"
        "&hourly=temperature_2m,precipitation_probability,precipitation,weather_code"
        "&daily=weather_code,temperature_2m_max,temperature_2m_min",
        LOCATION_LAT, LOCATION_LON, OPEN_METEO_MODEL, OPEN_METEO_TIMEZONE);
}

constexpr int8_t ENC_TRANSITION_TABLE[16] = {
     0, -1,  1,  0,
     1,  0,  0, -1,
    -1,  0,  0,  1,
     0,  1, -1,  0,
};

MatrixPanel_I2S_DMA* display = nullptr;
bool bleInitialized = false;
bool ntpSynced = false;

volatile int32_t encoderRawSteps = 0;
volatile uint8_t encoderPrevState = 0;
int32_t encoderDetents = 0;

uint8_t currentView = 0;
uint32_t lastInteractionMs = 0;
uint32_t lastWeatherAttemptMs = 0;
bool lastWeatherOk = false;
int lastDisplayedMinute = -1;

// Shared BLE state written from BLE stack task, read from loop()
portMUX_TYPE bleMux = portMUX_INITIALIZER_UNLOCKED;
ShellyReading bleSharedReading;
uint32_t bleSharedTimestampMs = 0;
bool bleDataDirty = false;

ShellyReading balconyReading;
uint32_t balconyTimestampMs = 0;
WeatherData weather;

// ============================================================================
// KY-040 Encoder ISR
// ============================================================================
void IRAM_ATTR onEncoderEdge() {
    const uint8_t curr = (static_cast<uint8_t>(digitalRead(PIN_ENC_CLK)) << 1) |
                         static_cast<uint8_t>(digitalRead(PIN_ENC_DT));
    const uint8_t idx = ((encoderPrevState & 0x03) << 2) | (curr & 0x03);
    encoderRawSteps += ENC_TRANSITION_TABLE[idx];
    encoderPrevState = curr;
}

// ============================================================================
// Background BLE Scanner (Shelly BLU H&T BTHome v2)
// ============================================================================
void onBleDeviceFound(const BLEAdvertisedDevice& device) {
    if (!device.haveServiceData()) {
        return;
    }

    constexpr BLEUUID targetUuid = BLEUUID::from16(BTHOME_SERVICE_UUID);
    const size_t count = device.getServiceDataCount();
    for (size_t idx = 0; idx < count; ++idx) {
        if (device.getServiceDataUUID(idx) != targetUuid) {
            continue;
        }

        size_t len = 0;
        const uint8_t* bytes = device.getServiceData(idx, &len);
        if (!bytes || len == 0) {
            continue;
        }

        ShellyReading candidate;
        if (parseBTHomeV2(bytes, len, candidate)) {
            candidate.rssi = device.getRSSI();
            const String addr = device.getAddress().toString();
            strncpy(candidate.address, addr.c_str(), sizeof(candidate.address) - 1);
            candidate.address[sizeof(candidate.address) - 1] = '\0';

            portENTER_CRITICAL(&bleMux);
            bleSharedReading = candidate;
            bleSharedTimestampMs = millis();
            bleDataDirty = true;
            portEXIT_CRITICAL(&bleMux);
        }
    }
}

void initBleOnce() {
    if (bleInitialized) {
        return;
    }
    BLE.begin("family-weather-matrix");
    BLEScan scan = BLE.getScan();
    scan.onResult(onBleDeviceFound);
    scan.setActiveScan(false);
    scan.setFilterDuplicates(false);
    scan.setInterval(120);
    scan.setWindow(80);
    bleInitialized = true;
}

void startBackgroundBleScan() {
    initBleOnce();
    BLEScan scan = BLE.getScan();
    if (!scan.isScanning()) {
        scan.clearResults();
        scan.start(0, false);  // Continuous non-blocking passive scan
        Serial.println("[BLE] Background passive scan started");
    }
}

void pauseBackgroundBleScan() {
    if (!bleInitialized) {
        return;
    }
    BLEScan scan = BLE.getScan();
    if (scan.isScanning()) {
        scan.stop();
        scan.clearResults();
        Serial.println("[BLE] Background scan paused for WiFi");
    }
}

// ============================================================================
// Open-Meteo Fetch (WiFi <-> BLE Time-Sliced)
// ============================================================================
void drawStatusBanner(const char* line1, const char* line2 = nullptr) {
    display->clearScreen();
    display->setTextWrap(false);
    display->setTextSize(1);
    display->setTextColor(ui::COL_CYAN);
    display->setCursor(4, 22);
    display->print(line1);
    if (line2) {
        display->setTextColor(ui::COL_GRAY);
        display->setCursor(4, 36);
        display->print(line2);
    }
}

WindowForecast aggregateHourlyWindow(JsonArrayConst temps,
                                     JsonArrayConst rainProbs,
                                     JsonArrayConst rainMms,
                                     JsonArrayConst wmoCodes,
                                     size_t startHour,
                                     size_t endHour) {
    WindowForecast w;
    if (temps.size() <= endHour || rainProbs.size() <= endHour ||
        rainMms.size() <= endHour || wmoCodes.size() <= endHour) {
        return w;
    }

    w.valid = true;
    w.minTempC = 999.0f;
    w.maxTempC = -999.0f;
    uint8_t bestSeverity = 0;

    for (size_t h = startHour; h <= endHour; ++h) {
        const float t = temps[h] | 0.0f;
        const uint8_t rp = rainProbs[h] | 0;
        const float rm = rainMms[h] | 0.0f;
        const uint8_t code = wmoCodes[h] | 0;

        if (t < w.minTempC) w.minTempC = t;
        if (t > w.maxTempC) w.maxTempC = t;
        if (rp > w.maxRainProb) w.maxRainProb = rp;
        w.totalRainMm += rm;

        const uint8_t sev = wmoSeverity(code);
        if (sev >= bestSeverity) {
            bestSeverity = sev;
            w.worstWmoCode = code;
        }
    }
    return w;
}

bool fetchOpenMeteo(WeatherData& out) {
    WiFiClientSecure client;
    // ponytail: skip root CA bundle to avoid cert expiry maintenance on embedded flash;
    // upgrade to esp_crt_bundle_attach() if TLS pinning is ever required.
    client.setInsecure();

    char url[384];
    buildOpenMeteoUrl(url, sizeof(url));
    Serial.printf("[HTTP] Fetching %s (%.4f, %.4f) [%s]\n",
                  LOCATION_NAME, LOCATION_LAT, LOCATION_LON, OPEN_METEO_MODEL);

    HTTPClient http;
    http.useHTTP10(true);  // Avoid chunked transfer encoding on raw getStream()
    http.setTimeout(10000);
    if (!http.begin(client, url)) {
        Serial.println("[HTTP] Failed to initialize Open-Meteo client");
        return false;
    }

    const int code = http.GET();
    if (code != HTTP_CODE_OK) {
        Serial.printf("[HTTP] Open-Meteo GET failed: %d\n", code);
        http.end();
        return false;
    }

    // Filter only the fields we use to keep ArduinoJson heap usage tiny
    JsonDocument filter;
    filter["current"]["temperature_2m"] = true;
    filter["current"]["weather_code"] = true;
    filter["current"]["pressure_msl"] = true;
    filter["current"]["is_day"] = true;
    filter["hourly"]["temperature_2m"] = true;
    filter["hourly"]["precipitation_probability"] = true;
    filter["hourly"]["precipitation"] = true;
    filter["hourly"]["weather_code"] = true;
    filter["daily"]["time"] = true;
    filter["daily"]["weather_code"] = true;
    filter["daily"]["temperature_2m_max"] = true;
    filter["daily"]["temperature_2m_min"] = true;

    JsonDocument doc;
    const DeserializationError err =
        deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
    http.end();

    if (err) {
        Serial.printf("[JSON] Open-Meteo parse error: %s\n", err.c_str());
        return false;
    }
    if (!doc["current"]["temperature_2m"].is<float>()) {
        Serial.println("[JSON] Open-Meteo response missing current.temperature_2m");
        return false;
    }

    WeatherData parsed;
    parsed.currentTempC = doc["current"]["temperature_2m"] | 0.0f;
    parsed.pressureMslHpa = doc["current"]["pressure_msl"] | 0.0f;
    parsed.currentWmoCode = doc["current"]["weather_code"] | 0;
    parsed.isDay = (doc["current"]["is_day"] | 1) != 0;

    JsonArrayConst hTemp = doc["hourly"]["temperature_2m"].as<JsonArrayConst>();
    JsonArrayConst hProb = doc["hourly"]["precipitation_probability"].as<JsonArrayConst>();
    JsonArrayConst hRain = doc["hourly"]["precipitation"].as<JsonArrayConst>();
    JsonArrayConst hWmo = doc["hourly"]["weather_code"].as<JsonArrayConst>();

    parsed.morning = aggregateHourlyWindow(hTemp, hProb, hRain, hWmo, 8, 12);
    parsed.afternoon = aggregateHourlyWindow(hTemp, hProb, hRain, hWmo, 14, 17);

    constexpr size_t TIMELINE_HOURS[3] = {8, 13, 18};
    for (int i = 0; i < 3; ++i) {
        const size_t h = TIMELINE_HOURS[i];
        if (hTemp.size() > h && hProb.size() > h && hWmo.size() > h) {
            parsed.timeline[i].valid = true;
            parsed.timeline[i].tempC = hTemp[h] | 0.0f;
            parsed.timeline[i].rainProb = hProb[h] | 0;
            parsed.timeline[i].wmoCode = hWmo[h] | 0;
        }
    }

    JsonArrayConst dTime = doc["daily"]["time"].as<JsonArrayConst>();
    JsonArrayConst dWmo = doc["daily"]["weather_code"].as<JsonArrayConst>();
    JsonArrayConst dMin = doc["daily"]["temperature_2m_min"].as<JsonArrayConst>();
    JsonArrayConst dMax = doc["daily"]["temperature_2m_max"].as<JsonArrayConst>();

    for (int i = 0; i < 4; ++i) {
        if (dTime.size() > static_cast<size_t>(i) && dWmo.size() > static_cast<size_t>(i) &&
            dMin.size() > static_cast<size_t>(i) && dMax.size() > static_cast<size_t>(i)) {
            parsed.daily[i].valid = true;
            parsed.daily[i].weekdayIdx = weekdayFromIsoDate(dTime[i] | "");
            parsed.daily[i].wmoCode = dWmo[i] | 0;
            parsed.daily[i].minTempC = dMin[i] | 0.0f;
            parsed.daily[i].maxTempC = dMax[i] | 0.0f;
        }
    }

    parsed.valid = true;
    out = parsed;
    Serial.printf("[WEATHER] Updated: %.1f C, WMO=%u, %.0f hPa\n",
                  out.currentTempC, out.currentWmoCode, out.pressureMslHpa);
    return true;
}

void refreshWeatherViaWifi(bool showStatus) {
    lastWeatherAttemptMs = millis();

#ifdef USING_EXAMPLE_SECRETS
    Serial.println("[WIFI] include/secrets.h missing; copy include/secrets.example.h and set credentials.");
    if (showStatus && !weather.valid) {
        drawStatusBanner(LABEL_NO_WIFI, "secrets.h");
    }
    return;
#endif

    pauseBackgroundBleScan();

    if (showStatus && !weather.valid) {
        drawStatusBanner(LABEL_WIFI_CONNECT);
    }

    Serial.printf("[WIFI] Connecting to %s...\n", WIFI_SSID);
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    const uint32_t startMs = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - startMs) < WIFI_CONNECT_TIMEOUT_MS) {
        delay(200);
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf("[WIFI] Connected (%s)\n", WiFi.localIP().toString().c_str());

        if (!ntpSynced) {
            configTzTime(TZ_ZURICH, "pool.ntp.org", "time.google.com");
            struct tm timeinfo{};
            if (getLocalTime(&timeinfo, 3000)) {
                ntpSynced = true;
                Serial.printf("[NTP] Synced: %02d:%02d\n", timeinfo.tm_hour, timeinfo.tm_min);
            }
        }

        if (showStatus && !weather.valid) {
            drawStatusBanner(LABEL_WEATHER_LOAD);
        }

        WeatherData fresh;
        if (fetchOpenMeteo(fresh)) {
            weather = fresh;
            lastWeatherOk = true;
        } else {
            lastWeatherOk = false;
        }
    } else {
        Serial.println("[WIFI] Connection timed out");
        lastWeatherOk = false;
    }

    // Power down WiFi radio completely so BLE + HUB75 DMA run contention-free
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    startBackgroundBleScan();
}

// ============================================================================
// UI Rendering (64x64)
// ============================================================================
void drawCompactTemp(int16_t x, int16_t y, float tempC) {
    const uint16_t col = ui::tempColor(tempC);
    const int tenths = static_cast<int>(lroundf(tempC * 10.0f));
    const bool neg = tenths < 0;
    const int absTenths = neg ? -tenths : tenths;
    const int whole = absTenths / 10;
    const int frac = absTenths % 10;

    char wholeBuf[16];
    snprintf(wholeBuf, sizeof(wholeBuf), "%s%d", neg ? "-" : "", whole);

    display->setTextColor(col);
    display->setTextSize(2);
    display->setCursor(x, y);
    display->print(wholeBuf);

    const int16_t fracX = x + static_cast<int16_t>(strlen(wholeBuf)) * 12;
    char fracBuf[6];
    snprintf(fracBuf, sizeof(fracBuf), ".%d", frac);
    display->setTextSize(1);
    display->setCursor(fracX, y + 7);
    display->print(fracBuf);

    // Tiny 2x2 degree square
    const int16_t degX = fracX + 12;
    if (degX + 2 < PANEL_RES_X) {
        display->drawRect(degX, y + 1, 2, 2, col);
    }
}

void drawClothingRow(int16_t y, const char* label, uint16_t labelCol, const WindowForecast& w) {
    display->setTextSize(1);
    display->setTextColor(labelCol);
    display->setCursor(1, y + 1);
    display->print(label);

    if (!w.valid) {
        display->setTextColor(ui::COL_GRAY);
        display->setCursor(22, y + 5);
        display->print("--");
        return;
    }

    char tempBuf[8];
    snprintf(tempBuf, sizeof(tempBuf), "%dC", static_cast<int>(lroundf(w.minTempC)));
    display->setTextColor(ui::tempColor(w.minTempC));
    display->setCursor(1, y + 10);
    display->print(tempBuf);

    const ClothingAdvice advice = recommendClothing(w);
    ui::drawHeadwear11(*display, 22, y + 3, advice.head);
    ui::drawOuterwear11(*display, 36, y + 3, advice.body);
    ui::drawRainGear11(*display, 50, y + 3, advice.rainGear);
}

void drawView0Home() {
    display->clearScreen();
    display->setTextWrap(false);

    // Top weather icon (from Open-Meteo current)
    if (weather.valid) {
        ui::drawWeatherIcon12(*display, 2, 3, weather.currentWmoCode, weather.isDay);
    }

    // Live balcony temperature (prefer fresh Shelly reading, else Open-Meteo fallback)
    const uint32_t now = millis();
    const bool hasBalcony = balconyReading.valid && balconyReading.hasTemp &&
                            (now - balconyTimestampMs) < SHELLY_STALE_MS;

    if (hasBalcony) {
        drawCompactTemp(16, 2, balconyReading.tempC);
        const uint16_t dotCol = ((now - balconyTimestampMs) < SHELLY_FRESH_MS)
                                    ? ui::COL_GREEN
                                    : ui::COL_YELLOW;
        display->fillRect(61, 2, 2, 2, dotCol);
    } else if (weather.valid) {
        drawCompactTemp(16, 2, weather.currentTempC);
        display->fillRect(61, 2, 2, 2, ui::COL_GRAY);
    } else {
        display->setTextSize(1);
        display->setTextColor(ui::COL_GRAY);
        display->setCursor(18, 6);
        display->print(LABEL_NO_DATA);
    }

    display->drawFastHLine(1, 19, 62, ui::COL_DARK_GRAY);
    drawClothingRow(21, LABEL_MORNING, ui::COL_YELLOW, weather.morning);
    display->drawFastHLine(1, 41, 62, ui::COL_DARK_GRAY);
    drawClothingRow(43, LABEL_AFTERNOON, ui::COL_CYAN, weather.afternoon);
}

void drawView1DayTimeline() {
    display->clearScreen();
    display->setTextWrap(false);
    display->setTextSize(1);

    display->setTextColor(ui::COL_WHITE);
    display->setCursor(2, 1);
    display->print(LABEL_DAY_TITLE);

    struct tm timeinfo{};
    if (ntpSynced && getLocalTime(&timeinfo, 10)) {
        char timeBuf[6];
        snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", timeinfo.tm_hour, timeinfo.tm_min);
        display->setTextColor(ui::COL_CYAN);
        display->setCursor(33, 1);
        display->print(timeBuf);
        lastDisplayedMinute = timeinfo.tm_min;
    }

    display->drawFastHLine(0, 10, 64, ui::COL_DARK_GRAY);

    constexpr const char* HOUR_LABELS[3] = {LABEL_HOUR_08, LABEL_HOUR_13, LABEL_HOUR_18};
    for (int i = 0; i < 3; ++i) {
        const int16_t colX = i * 21;
        display->setTextColor(ui::COL_GRAY);
        display->setCursor(colX + 2, 13);
        display->print(HOUR_LABELS[i]);

        const TimelineSlot& s = weather.timeline[i];
        if (!s.valid) {
            continue;
        }

        ui::drawWeatherIcon12(*display, colX + 4, 23, s.wmoCode, true);

        char tBuf[8];
        snprintf(tBuf, sizeof(tBuf), "%dC", static_cast<int>(lroundf(s.tempC)));
        display->setTextColor(ui::tempColor(s.tempC));
        display->setCursor(colX + 2, 38);
        display->print(tBuf);

        // Rain probability bar + percentage
        display->drawRect(colX + 2, 49, 17, 5, ui::COL_DARK_GRAY);
        const int16_t fillW = static_cast<int16_t>((static_cast<uint32_t>(s.rainProb) * 15) / 100);
        if (fillW > 0) {
            display->fillRect(colX + 3, 50, fillW, 3, ui::COL_BLUE);
        }

        char rBuf[6];
        const uint8_t cappedProb = (s.rainProb > 99) ? 99 : s.rainProb;
        snprintf(rBuf, sizeof(rBuf), "%u%%", cappedProb);
        display->setTextColor(s.rainProb >= 40 ? ui::COL_CYAN : ui::COL_GRAY);
        display->setCursor(colX + 2, 56);
        display->print(rBuf);
    }
}

void drawView2FourDayTrend() {
    display->clearScreen();
    display->setTextWrap(false);
    display->setTextSize(1);

    display->setTextColor(ui::COL_WHITE);
    display->setCursor(2, 1);
    display->print(LABEL_TREND_TITLE);

    if (weather.valid && weather.pressureMslHpa > 800.0f) {
        char pBuf[8];
        snprintf(pBuf, sizeof(pBuf), "%.0f", weather.pressureMslHpa);
        display->setTextColor(ui::COL_GRAY);
        display->setCursor(39, 1);
        display->print(pBuf);
    }

    display->drawFastHLine(0, 10, 64, ui::COL_DARK_GRAY);

    for (int i = 0; i < 4; ++i) {
        const int16_t colX = i * 16;
        const DailySlot& d = weather.daily[i];
        if (!d.valid) {
            continue;
        }

        display->setTextColor(i == 0 ? ui::COL_YELLOW : ui::COL_GRAY);
        display->setCursor(colX + 2, 13);
        display->print(WEEKDAY_LABELS[d.weekdayIdx % 7]);

        ui::drawWeatherIcon12(*display, colX + 2, 23, d.wmoCode, true);

        char buf[6];
        snprintf(buf, sizeof(buf), "%d", static_cast<int>(lroundf(d.maxTempC)));
        display->setTextColor(ui::COL_ORANGE);
        display->setCursor(colX + 2, 39);
        display->print(buf);

        snprintf(buf, sizeof(buf), "%d", static_cast<int>(lroundf(d.minTempC)));
        display->setTextColor(ui::COL_CYAN);
        display->setCursor(colX + 2, 51);
        display->print(buf);
    }
}

void renderCurrentView() {
    switch (currentView) {
        case 0:
            drawView0Home();
            break;
        case 1:
            drawView1DayTimeline();
            break;
        case 2:
            drawView2FourDayTrend();
            break;
        default:
            break;
    }
}

}  // namespace

void setup() {
    Serial.begin(115200);
    delay(300);
    Serial.println();
    Serial.println("=== family-weather-matrix: Phase 2 Weather Station ===");
    Serial.printf("Flash: %lu MB, PSRAM: %lu bytes\n",
                  static_cast<unsigned long>(ESP.getFlashChipSize() / (1024 * 1024)),
                  static_cast<unsigned long>(ESP.getPsramSize()));

    // Configure HUB75 DMA display (Waveshare 64x64 with PIN_D = -1)
    HUB75_I2S_CFG::i2s_pins pins = {
        PIN_R1, PIN_G1, PIN_B1,
        PIN_R2, PIN_G2, PIN_B2,
        PIN_A,  PIN_B,  PIN_C,  PIN_D, PIN_E,
        PIN_LAT, PIN_OE, PIN_CLK
    };

    HUB75_I2S_CFG mxconfig(PANEL_RES_X, PANEL_RES_Y, PANEL_CHAIN, pins);
    mxconfig.clkphase = false;

    display = new MatrixPanel_I2S_DMA(mxconfig);
    if (!display->begin()) {
        Serial.println("[ERR] HUB75 display initialization failed!");
        while (true) {
            delay(1000);
        }
    }

    const uint8_t safeBrightness = min(DEFAULT_BRIGHTNESS, MAX_BRIGHTNESS);
    display->setBrightness8(safeBrightness);
    display->clearScreen();

    // Configure KY-040 rotary encoder
    pinMode(PIN_ENC_CLK, INPUT_PULLUP);
    pinMode(PIN_ENC_DT, INPUT_PULLUP);
    pinMode(PIN_ENC_SW, INPUT_PULLUP);

    encoderPrevState = (static_cast<uint8_t>(digitalRead(PIN_ENC_CLK)) << 1) |
                       static_cast<uint8_t>(digitalRead(PIN_ENC_DT));
    attachInterrupt(digitalPinToInterrupt(PIN_ENC_CLK), onEncoderEdge, CHANGE);
    attachInterrupt(digitalPinToInterrupt(PIN_ENC_DT), onEncoderEdge, CHANGE);

    // Fetch initial Open-Meteo forecast (turns WiFi off afterwards and starts passive BLE scan)
    refreshWeatherViaWifi(true);
    startBackgroundBleScan();

    lastInteractionMs = millis();
    renderCurrentView();
}

void loop() {
    const uint32_t now = millis();

    // 1. Check for fresh background Shelly BLU H&T reading
    bool gotNewBle = false;
    portENTER_CRITICAL(&bleMux);
    if (bleDataDirty) {
        balconyReading = bleSharedReading;
        balconyTimestampMs = bleSharedTimestampMs;
        bleDataDirty = false;
        gotNewBle = true;
    }
    portEXIT_CRITICAL(&bleMux);

    if (gotNewBle) {
        Serial.printf("[BLE] Balcony update (%s): T=%.1f C, H=%.0f%%, Bat=%u%%, RSSI=%d dBm\n",
                      balconyReading.address, balconyReading.tempC, balconyReading.humidityPct,
                      balconyReading.batteryPct, balconyReading.rssi);
        if (currentView == 0) {
            renderCurrentView();
        }
    }

    // 2. Rotary encoder view switching
    noInterrupts();
    const int32_t rawSteps = encoderRawSteps;
    interrupts();

    const int32_t halfStep = ENC_STEPS_PER_DETENT / 2;
    const int32_t detents = (rawSteps >= 0)
                                ? (rawSteps + halfStep) / ENC_STEPS_PER_DETENT
                                : (rawSteps - halfStep) / ENC_STEPS_PER_DETENT;
    if (detents != encoderDetents) {
        const int32_t delta = detents - encoderDetents;
        encoderDetents = detents;
        currentView = static_cast<uint8_t>(
            ((static_cast<int32_t>(currentView) + delta) % NUM_VIEWS + NUM_VIEWS) % NUM_VIEWS);
        lastInteractionMs = now;
        Serial.printf("[UI] View -> %u\n", currentView);
        renderCurrentView();
    }

    // 3. Encoder button: short click -> return Home; long press (>= 1.5s) -> refresh weather
    static bool lastBtnState = HIGH;
    static bool stableBtnState = HIGH;
    static uint32_t lastDebounceMs = 0;
    static uint32_t pressStartMs = 0;
    static bool longPressHandled = false;

    const bool reading = digitalRead(PIN_ENC_SW);
    if (reading != lastBtnState) {
        lastDebounceMs = now;
        lastBtnState = reading;
    }

    if ((now - lastDebounceMs) >= BUTTON_DEBOUNCE_MS && reading != stableBtnState) {
        stableBtnState = reading;
        if (stableBtnState == LOW) {
            pressStartMs = now;
            longPressHandled = false;
        } else if (!longPressHandled) {
            // Short click -> jump to Home (View 0)
            lastInteractionMs = now;
            if (currentView != 0) {
                currentView = 0;
                Serial.println("[UI] Button -> Home");
                renderCurrentView();
            }
        }
    }

    if (stableBtnState == LOW && !longPressHandled && (now - pressStartMs) >= LONG_PRESS_MS) {
        longPressHandled = true;
        Serial.println("[UI] Long press -> Manual weather refresh");
        refreshWeatherViaWifi(false);
        renderCurrentView();
    }

    // 4. Auto-return to Home after 30s of inactivity on secondary views
    if (currentView != 0 && (now - lastInteractionMs) >= AUTO_HOME_TIMEOUT_MS) {
        currentView = 0;
        Serial.println("[UI] Auto-return -> Home");
        renderCurrentView();
    }

    // 5. Periodic Open-Meteo refresh (every 15 min, or retry after 2 min on failure)
    const uint32_t refreshInterval = lastWeatherOk ? WEATHER_REFRESH_OK_MS : WEATHER_REFRESH_RETRY_MS;
    if ((now - lastWeatherAttemptMs) >= refreshInterval) {
        refreshWeatherViaWifi(false);
        renderCurrentView();
    }

    // 6. Keep clock updated once per minute on View 1
    if (currentView == 1 && ntpSynced) {
        struct tm timeinfo{};
        if (getLocalTime(&timeinfo, 5) && timeinfo.tm_min != lastDisplayedMinute) {
            renderCurrentView();
        }
    }

    delay(10);
}
