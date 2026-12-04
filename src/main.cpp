#include <Arduino.h>
#include <BLE.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>

#include "bthome_v2.h"
#include "hardware_config.h"
#include "labels_de.h"

namespace {

constexpr uint8_t NUM_SCREENS = 3;
// Standard KY-040 produces 4 quadrature transitions per mechanical detent.
// Change to 2 if your encoder only emits half a cycle per detent.
constexpr int8_t ENC_STEPS_PER_DETENT = 4;
constexpr uint32_t BUTTON_DEBOUNCE_MS = 50;

// Quadrature state transition table indexed by (prev_ab << 2) | curr_ab.
constexpr int8_t ENC_TRANSITION_TABLE[16] = {
     0, -1,  1,  0,
     1,  0,  0, -1,
    -1,  0,  0,  1,
     0,  1, -1,  0,
};

MatrixPanel_I2S_DMA* display = nullptr;
bool bleInitialized = false;
ShellyReading scanLatest;
uint32_t scanTotalPackets = 0;

volatile int32_t encoderRawSteps = 0;
volatile uint8_t encoderPrevState = 0;

int32_t encoderDetents = 0;
uint8_t currentScreen = 0;
bool scanAttempted = false;
ShellyReading lastReading;

uint16_t colorWhite = 0;
uint16_t colorRed = 0;
uint16_t colorGreen = 0;
uint16_t colorBlue = 0;
uint16_t colorCyan = 0;
uint16_t colorYellow = 0;
uint16_t colorGray = 0;

void IRAM_ATTR onEncoderEdge() {
    const uint8_t curr = (static_cast<uint8_t>(digitalRead(PIN_ENC_CLK)) << 1) |
                         static_cast<uint8_t>(digitalRead(PIN_ENC_DT));
    const uint8_t idx = ((encoderPrevState & 0x03) << 2) | (curr & 0x03);
    encoderRawSteps += ENC_TRANSITION_TABLE[idx];
    encoderPrevState = curr;
}

void onBleDeviceFound(const BLEAdvertisedDevice& device) {
    ++scanTotalPackets;
    if (!device.haveServiceData()) {
        return;
    }

    constexpr BLEUUID targetUuid = BLEUUID::from16(BTHOME_SERVICE_UUID);
    const size_t count = device.getServiceDataCount();
    for (size_t idx = 0; idx < count; ++idx) {
        const BLEUUID svcUuid = device.getServiceDataUUID(idx);
        if (svcUuid != targetUuid) {
            Serial.printf("[BLE] Other service data from %s (RSSI %d): UUID=%s\n",
                          device.getAddress().toString().c_str(),
                          static_cast<int>(device.getRSSI()),
                          svcUuid.toString().c_str());
            continue;
        }

        size_t len = 0;
        const uint8_t* bytes = device.getServiceData(idx, &len);
        if (!bytes || len == 0) {
            continue;
        }

        const String addr = device.getAddress().toString();
        Serial.printf("[BLE] BTHome packet from %s (RSSI %d), %u bytes: ",
                      addr.c_str(),
                      static_cast<int>(device.getRSSI()),
                      static_cast<unsigned>(len));
        for (size_t b = 0; b < len; ++b) {
            Serial.printf("%02X ", bytes[b]);
        }
        Serial.println();

        ShellyReading candidate;
        if (parseBTHomeV2(bytes, len, candidate)) {
            candidate.rssi = device.getRSSI();
            strncpy(candidate.address, addr.c_str(), sizeof(candidate.address) - 1);
            candidate.address[sizeof(candidate.address) - 1] = '\0';
            scanLatest = candidate;
            Serial.printf("[BLE] Parsed -> Temp: %.1f C, Humidity: %.1f%%, Battery: %u%%\n",
                          scanLatest.tempC, scanLatest.humidityPct, scanLatest.batteryPct);
        }
    }
}

void initBleOnce() {
    if (bleInitialized) {
        return;
    }
    Serial.println("[BLE] Initializing BLE scanner...");
    BLE.begin("family-weather-matrix");
    BLEScan scan = BLE.getScan();
    scan.onResult(onBleDeviceFound);
    scan.setActiveScan(false);  // Passive scan is enough for BTHome advertisements
    scan.setFilterDuplicates(false);
    scan.setInterval(100);
    scan.setWindow(99);
    bleInitialized = true;
}

void drawScreen0RgbTest() {
    display->clearScreen();
    display->setTextSize(1);
    display->setTextWrap(false);

    // Outer 1px border
    display->drawRect(0, 0, PANEL_RES_X, PANEL_RES_Y, colorWhite);

    // Title
    display->setTextColor(colorWhite);
    display->setCursor(8, 4);
    display->print(LABEL_RGB_TEST);

    // R / G / B test squares
    display->fillRect(6, 18, 14, 14, colorRed);
    display->fillRect(25, 18, 14, 14, colorGreen);
    display->fillRect(44, 18, 14, 14, colorBlue);

    // Live encoder counter
    display->setTextColor(colorYellow);
    display->setCursor(8, 40);
    display->print(LABEL_ENC_PREFIX);
    display->print(encoderDetents);

    // Screen index indicator
    display->setTextColor(colorGray);
    display->setCursor(23, 52);
    display->print("1/3");
}

void drawScreen1RowAlignment() {
    display->clearScreen();
    display->setTextSize(1);
    display->setTextWrap(false);

    // Top half (rows 0..31) in green
    display->drawRect(0, 0, PANEL_RES_X, PANEL_RES_Y / 2, colorGreen);
    display->setTextColor(colorGreen);
    display->setCursor(5, 12);
    display->print(LABEL_TOP_HALF);

    // Bottom half (rows 32..63) in blue
    display->drawRect(0, PANEL_RES_Y / 2, PANEL_RES_X, PANEL_RES_Y / 2, colorBlue);
    display->setTextColor(colorBlue);
    display->setCursor(8, 44);
    display->print(LABEL_BOTTOM_HALF);

    // Red diagonal across full 64x64 matrix to expose row-addressing glitches
    display->drawLine(0, 0, PANEL_RES_X - 1, PANEL_RES_Y - 1, colorRed);
}

void drawScreen2ShellyBle(bool scanning) {
    display->clearScreen();
    display->setTextSize(1);
    display->setTextWrap(false);

    display->setTextColor(colorCyan);
    display->setCursor(14, 3);
    display->print(LABEL_BLE_TITLE);
    display->drawFastHLine(2, 13, PANEL_RES_X - 4, colorCyan);

    if (scanning) {
        display->setTextColor(colorYellow);
        display->setCursor(8, 28);
        display->print(LABEL_BLE_SCANNING);
        return;
    }

    if (!scanAttempted) {
        display->setTextColor(colorYellow);
        display->setCursor(8, 28);
        display->print(LABEL_BLE_PRESS);
        display->setTextColor(colorGray);
        display->setCursor(23, 52);
        display->print("3/3");
        return;
    }

    if (!lastReading.valid) {
        display->setTextColor(colorRed);
        display->setCursor(2, 24);
        display->print(LABEL_BLE_NONE);
        display->setTextColor(colorYellow);
        display->setCursor(8, 40);
        display->print(LABEL_BLE_PRESS);
        return;
    }

    char buf[16];
    display->setTextColor(colorWhite);
    display->setCursor(4, 18);
    if (lastReading.hasTemp) {
        snprintf(buf, sizeof(buf), "%s%.1fC", LABEL_BLE_TEMP, lastReading.tempC);
    } else {
        snprintf(buf, sizeof(buf), "%s--", LABEL_BLE_TEMP);
    }
    display->print(buf);

    display->setTextColor(colorCyan);
    display->setCursor(4, 30);
    if (lastReading.hasHumidity) {
        snprintf(buf, sizeof(buf), "%s%.0f%%", LABEL_BLE_HUM, lastReading.humidityPct);
    } else {
        snprintf(buf, sizeof(buf), "%s--", LABEL_BLE_HUM);
    }
    display->print(buf);

    display->setTextColor(colorGreen);
    display->setCursor(4, 42);
    if (lastReading.hasBattery) {
        snprintf(buf, sizeof(buf), "%s%u%%", LABEL_BLE_BAT, lastReading.batteryPct);
    } else {
        snprintf(buf, sizeof(buf), "%s--", LABEL_BLE_BAT);
    }
    display->print(buf);

    display->setTextColor(colorGray);
    display->setCursor(4, 54);
    snprintf(buf, sizeof(buf), "%ddBm", lastReading.rssi);
    display->print(buf);
}

void renderCurrentScreen() {
    switch (currentScreen) {
        case 0:
            drawScreen0RgbTest();
            break;
        case 1:
            drawScreen1RowAlignment();
            break;
        case 2:
            drawScreen2ShellyBle(false);
            break;
        default:
            break;
    }
}

void runShellyBleScan() {
    initBleOnce();
    scanLatest = ShellyReading{};
    scanTotalPackets = 0;
    drawScreen2ShellyBle(true);

    Serial.printf("[BLE] Scanning for Shelly BLU H&T (UUID 0x%04X) for %lus...\n",
                  BTHOME_SERVICE_UUID, static_cast<unsigned long>(BLE_SCAN_DURATION_SEC));
    Serial.println("[BLE] Tip: press the button on the Shelly BLU H&T to trigger an immediate broadcast.");

    BLEScan scan = BLE.getScan();
    BLEScan::Results results = scan.startBlocking(BLE_SCAN_DURATION_SEC * 1000UL);
    Serial.printf("[BLE] Scan complete: %lu packets, %u unique devices\n",
                  static_cast<unsigned long>(scanTotalPackets),
                  static_cast<unsigned>(results.size()));
    scan.clearResults();

    scanAttempted = true;
    if (scanLatest.valid) {
        lastReading = scanLatest;
        Serial.printf("[BLE] Sensor found (%s): T=%.1f C, H=%.1f%%, Bat=%u%%, RSSI=%d dBm\n",
                      lastReading.address, lastReading.tempC, lastReading.humidityPct,
                      lastReading.batteryPct, lastReading.rssi);
    } else {
        lastReading = ShellyReading{};
        Serial.println("[BLE] No BTHome v2 sensor found during scan.");
    }

    renderCurrentScreen();
}

}  // namespace

void setup() {
    Serial.begin(115200);
    delay(300);
    Serial.println();
    Serial.println("=== family-weather-matrix: Phase 1 Hardware Test ===");
    Serial.printf("Flash: %lu MB, PSRAM: %lu bytes\n",
                  static_cast<unsigned long>(ESP.getFlashChipSize() / (1024 * 1024)),
                  static_cast<unsigned long>(ESP.getPsramSize()));

    // Configure HUB75 DMA display
    HUB75_I2S_CFG::i2s_pins pins = {
        PIN_R1, PIN_G1, PIN_B1,
        PIN_R2, PIN_G2, PIN_B2,
        PIN_A,  PIN_B,  PIN_C,  PIN_D, PIN_E,
        PIN_LAT, PIN_OE, PIN_CLK
    };

    HUB75_I2S_CFG mxconfig(PANEL_RES_X, PANEL_RES_Y, PANEL_CHAIN, pins);
    // Note: On this no-D-pin Waveshare 64x64 panel, if Screen 1 shows misaligned rows,
    // uncomment the shift-register line decoder (TYPE595 / SM5368) or SM5266P:
    // mxconfig.line_decoder = HUB75_I2S_CFG::SM5368;
    // mxconfig.line_decoder = HUB75_I2S_CFG::SM5266P;
    mxconfig.clkphase = false;

    display = new MatrixPanel_I2S_DMA(mxconfig);
    if (!display->begin()) {
        Serial.println("[ERR] HUB75 display initialization failed!");
        while (true) {
            delay(1000);
        }
    }

    // Power & eye safety cap (~20%)
    const uint8_t safeBrightness = min(DEFAULT_BRIGHTNESS, MAX_BRIGHTNESS);
    display->setBrightness8(safeBrightness);
    display->clearScreen();

    colorWhite  = display->color565(255, 255, 255);
    colorRed    = display->color565(255, 0, 0);
    colorGreen  = display->color565(0, 255, 0);
    colorBlue   = display->color565(0, 0, 255);
    colorCyan   = display->color565(0, 220, 255);
    colorYellow = display->color565(255, 220, 0);
    colorGray   = display->color565(120, 120, 120);

    // Configure KY-040 rotary encoder (3.3V logic)
    pinMode(PIN_ENC_CLK, INPUT_PULLUP);
    pinMode(PIN_ENC_DT, INPUT_PULLUP);
    pinMode(PIN_ENC_SW, INPUT_PULLUP);

    encoderPrevState = (static_cast<uint8_t>(digitalRead(PIN_ENC_CLK)) << 1) |
                       static_cast<uint8_t>(digitalRead(PIN_ENC_DT));
    attachInterrupt(digitalPinToInterrupt(PIN_ENC_CLK), onEncoderEdge, CHANGE);
    attachInterrupt(digitalPinToInterrupt(PIN_ENC_DT), onEncoderEdge, CHANGE);

    Serial.printf("[OK] Display initialized (%ux%u, brightness=%u/255)\n",
                  PANEL_RES_X, PANEL_RES_Y, safeBrightness);
    Serial.println("[OK] Rotate KY-040 to switch screens (0: RGB, 1: Rows, 2: Shelly BLE)");

    renderCurrentScreen();
}

void loop() {
    // 1. Handle rotary encoder movement
    noInterrupts();
    const int32_t rawSteps = encoderRawSteps;
    interrupts();

    const int32_t halfStep = ENC_STEPS_PER_DETENT / 2;
    const int32_t detents = (rawSteps >= 0)
                                ? (rawSteps + halfStep) / ENC_STEPS_PER_DETENT
                                : (rawSteps - halfStep) / ENC_STEPS_PER_DETENT;
    if (detents != encoderDetents) {
        encoderDetents = detents;
        currentScreen = static_cast<uint8_t>(((encoderDetents % NUM_SCREENS) + NUM_SCREENS) % NUM_SCREENS);
        Serial.printf("[ENC] raw=%ld detents=%ld -> screen=%u\n",
                      static_cast<long>(rawSteps),
                      static_cast<long>(encoderDetents),
                      currentScreen);
        renderCurrentScreen();
    }

    // 2. Handle rotary encoder push button (debounced falling edge)
    static bool lastBtnState = HIGH;
    static bool stableBtnState = HIGH;
    static uint32_t lastDebounceMs = 0;

    const bool reading = digitalRead(PIN_ENC_SW);
    if (reading != lastBtnState) {
        lastDebounceMs = millis();
        lastBtnState = reading;
    }

    if ((millis() - lastDebounceMs) >= BUTTON_DEBOUNCE_MS && reading != stableBtnState) {
        stableBtnState = reading;
        if (stableBtnState == LOW) {
            Serial.printf("[BTN] Pressed on screen %u\n", currentScreen);
            if (currentScreen == 2) {
                runShellyBleScan();
            } else {
                // On Screens 0/1, button press jumps directly to Shelly BLE screen?
                // Keep navigation predictable: only trigger BLE scan on Screen 2.
                Serial.println("[BTN] Switch to screen 2 (SHELLY) to start BLE scan.");
            }
        }
    }

    delay(5);
}
