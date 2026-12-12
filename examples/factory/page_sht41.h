#pragma once

#include "sht41.h"

namespace page_sht41 {

namespace {
constexpr uint32_t kSampleIntervalMs = 1000;

bool backFocused = false;
bool screenDirty = true;
int32_t encSnapshot = 0;
uint32_t lastSampleMs = 0;
float temperatureC = 0.0f;
float humidityRh = 0.0f;
const char* sampleError = nullptr;

void sample()
{
    lastSampleMs = millis();
    sampleError = sht41::readMeasurement(temperatureC, humidityRh);
    if (sampleError != nullptr) {
        Serial.printf("[SHT41] %s\n", sampleError);
    } else {
        Serial.printf("[SHT41] Temperature: %.2f C, Humidity: %.2f %%RH\n",
                      temperatureC, humidityRh);
    }
    screenDirty = true;
}
}  // namespace

void init()
{
    backFocused = false;
    encSnapshot = g.encRaw;
    sample();
}

void update()
{
    if (updateBinaryBackFocus(encSnapshot, backFocused)) {
        screenDirty = true;
    }
    if (takeEncoderButton() && backFocused) {
        requestExitSubPage();
        return;
    }
    if (millis() - lastSampleMs >= kSampleIntervalMs) {
        sample();
    }
}

void render()
{
    if (!screenDirty) {
        return;
    }

    gSubPageGfx.beginFrame();
    tft.fillScreen(TFT_BLACK);
    drawPageHeader("SHT41 Sensor", TFT_CYAN);

    if (sampleError != nullptr) {
        tft.setTextColor(TFT_ORANGE, TFT_BLACK);
        tft.drawString(sampleError, kMargin, 45, 2);
        tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
        tft.drawString("Check the 3.3 V I2C connection.", kMargin, 76, 2);
    } else {
        char value[32];
        tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
        tft.drawString("Temperature", kMargin, 36, 2);
        tft.drawString("Relative humidity", kMargin, 91, 2);
        tft.setTextColor(TFT_CYAN, TFT_BLACK);
        snprintf(value, sizeof(value), "%.2f C", temperatureC);
        tft.drawString(value, kMargin, 54, 4);
        snprintf(value, sizeof(value), "%.2f %%RH", humidityRh);
        tft.drawString(value, kMargin, 109, 4);
    }

    drawPageFooter("I2C 0x44  |  USB serial", backFocused);
    gSubPageGfx.endFrame();
    screenDirty = false;
}

void deinit()
{
    // Wire is shared with the factory app's onboard peripherals.
}

}  // namespace page_sht41
