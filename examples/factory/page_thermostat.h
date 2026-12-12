#pragma once

#include "sht41.h"

namespace page_thermostat {
namespace {
enum class View : uint8_t { Current, Target, Settings, Address, DutyCycle };
enum class SendResult : uint8_t { NotAttempted, Sent, Failed };

constexpr uint16_t kDefaultTarget = 200;
constexpr uint16_t kMinTarget = 50;
constexpr uint16_t kMaxTarget = 350;
constexpr int32_t kTargetStep = 5;
constexpr float kHalfSwingC = 0.5f;
constexpr uint32_t kSampleIntervalMs = 1000;
constexpr uint32_t kTargetDisplayMs = 5000;
constexpr uint8_t kJumperCount = 5;
constexpr uint8_t kDefaultOpenJumpers = page_salus::kThermostatOpenJumpers;
constexpr uint8_t kDefaultDutyCycle = 1;
constexpr uint32_t kRadioIntervalAtOnePercentMs = 60000;
constexpr uint32_t kRadioRetryIntervalMs = 60000;
constexpr uint32_t kRadioRefreshMs = 600000;
constexpr const char* kDutyCycleLabels[] = {"Off", "1%", "2%", "3%", "4%", "5%"};
constexpr uint8_t kDutyCycleCount = sizeof(kDutyCycleLabels) / sizeof(kDutyCycleLabels[0]);

View view = View::Current;
uint16_t target = kDefaultTarget;
uint16_t savedTarget = kDefaultTarget;
uint8_t openJumpers = kDefaultOpenJumpers;
uint8_t savedOpenJumpers = kDefaultOpenJumpers;
uint8_t dutyCycle = kDefaultDutyCycle;
uint8_t savedDutyCycle = kDefaultDutyCycle;
bool radioEnabled = false;
bool mayHaveRequestedHeat = false;
bool lastRequestOn = false;
SendResult lastSend = SendResult::NotAttempted;
bool refreshRequested = false;
uint32_t lastRequestMs = 0;
const char* radioMessage = nullptr;
uint8_t cursor = 0;
int32_t encSnapshot = 0;
uint32_t lastSampleMs = 0;
uint32_t lastTargetInputMs = 0;
float roomC = 0.0f;
float roomHumidityRh = 0.0f;
const char* sampleError = nullptr;
bool samplingStarted = false;
bool heatRequested = false;
bool dirty = true;

void updateDemand()
{
    if (sampleError != nullptr) {
        heatRequested = false;
        return;
    }
    const float targetC = target / 10.0f;
    if (roomC <= targetC - kHalfSwingC) {
        heatRequested = true;
    } else if (roomC >= targetC + kHalfSwingC) {
        heatRequested = false;
    }
}

void sample()
{
    lastSampleMs = millis();
    sampleError = sht41::readMeasurement(roomC, roomHumidityRh);
    updateDemand();
    if (view == View::Current || view == View::Target) {
        dirty = true;
    }
}

void serviceRadio()
{
    if (!radioEnabled && !mayHaveRequestedHeat) {
        return;
    }

    const bool requestOn = radioEnabled && heatRequested;
    const uint32_t now = millis();
    const uint32_t sinceAttempt = now - lastRequestMs;
    if (!refreshRequested && lastSend == SendResult::Sent && requestOn == lastRequestOn &&
        sinceAttempt < kRadioRefreshMs) {
        return;
    }
    // Cancel a possible heat request immediately. Limit further attempts if OFF fails.
    const bool cancelHeat = mayHaveRequestedHeat && !requestOn && lastRequestOn;
    const uint32_t dutyIntervalMs = dutyCycle == 0 ? 0 : kRadioIntervalAtOnePercentMs / dutyCycle;
    const uint32_t minIntervalMs = lastSend == SendResult::Failed
        ? max(dutyIntervalMs, kRadioRetryIntervalMs) : dutyIntervalMs;
    if (lastSend != SendResult::NotAttempted && sinceAttempt < minIntervalMs && !cancelHeat) {
        return;
    }

    refreshRequested = false;
    lastRequestOn = requestOn;
    lastRequestMs = now;
    const bool sent = page_salus::sendThermostatHeatRequest(requestOn, openJumpers);
    lastSend = sent ? SendResult::Sent : SendResult::Failed;
    mayHaveRequestedHeat = requestOn || (mayHaveRequestedHeat && !sent);
    radioMessage = sent ? nullptr : requestOn ? "ON send failed" : "OFF send failed; retry pending";
    dirty = true;
}

bool stopRadio()
{
    radioEnabled = false;
    serviceRadio();
    if (!mayHaveRequestedHeat) {
        radioMessage = nullptr;
    }
    return !mayHaveRequestedHeat;
}

void saveSettings()
{
    if (!gPrefsReady) {
        return;
    }
    if (target != savedTarget && gPrefs.putUShort("thermoTarget", target) != 0) {
        savedTarget = target;
    }
    if (openJumpers != savedOpenJumpers && gPrefs.putUChar("thermoAddr", openJumpers) != 0) {
        savedOpenJumpers = openJumpers;
    }
    if (dutyCycle != savedDutyCycle && gPrefs.putUChar("thermoDuty", dutyCycle) != 0) {
        savedDutyCycle = dutyCycle;
    }
}

void drawRow(const char* label, const uint8_t index, const int16_t y, const int16_t height)
{
    const bool selected = cursor == index;
    const uint16_t bg = selected ? TFT_CYAN : kUiCard;
    gSubPageGfx.fillRoundRect(8, y, gSubPageGfx.width() - 16, height, 5, bg);
    gSubPageGfx.setTextColor(selected ? TFT_BLACK : TFT_WHITE, bg);
    gSubPageGfx.drawString(label, 18, y + (height - 8) / 2, 1);
}
}  // namespace

void init()
{
    if (!samplingStarted) {
        if (gPrefsReady) {
            target = constrain(gPrefs.getUShort("thermoTarget", kDefaultTarget), kMinTarget, kMaxTarget);
            openJumpers = gPrefs.getUChar("thermoAddr", kDefaultOpenJumpers) & ((1U << kJumperCount) - 1U);
            const uint8_t storedDutyCycle = gPrefs.getUChar("thermoDuty", kDefaultDutyCycle);
            dutyCycle = storedDutyCycle < kDutyCycleCount ? storedDutyCycle : kDefaultDutyCycle;
            savedTarget = target;
            savedOpenJumpers = openJumpers;
            savedDutyCycle = dutyCycle;
        }
        samplingStarted = true;
        sample();
    }
    updateDemand();
    view = View::Current;
    cursor = 0;
    encSnapshot = g.encRaw;
    dirty = true;
}

void tick()
{
    if (samplingStarted && millis() - lastSampleMs >= kSampleIntervalMs) {
        sample();
    }
    serviceRadio();
}

bool radioInUse()
{
    return radioEnabled || mayHaveRequestedHeat;
}

void update()
{
    const int32_t delta = takeEncoderDelta(encSnapshot);
    const bool press = takeEncoderButton();
    const bool back = takeUserButton();

    if (view == View::Current || view == View::Target) {
        if (back) {
            if (stopRadio()) {
                requestExitSubPage();
            }
            dirty = true;
            return;
        }
        if (press) {
            if (view == View::Target) {
                // Leaving the target screen for settings discards the
                // uncommitted edit; the stored target stays in force.
                target = savedTarget;
            }
            saveSettings();
            view = View::Settings;
            cursor = 0;
        } else if (delta != 0) {
            if (view == View::Target) {
                const int32_t bounded = constrain(delta, -60, 60);
                target = constrain(target + bounded * kTargetStep, kMinTarget, kMaxTarget);
                // Demand is only committed when the target screen falls back
                // to the current readings, not while the encoder is turning.
            }
            view = View::Target;
            lastTargetInputMs = millis();
        } else if (view == View::Target && millis() - lastTargetInputMs >= kTargetDisplayMs) {
            saveSettings();
            updateDemand();
            refreshRequested = true;
            view = View::Current;
        } else {
            return;
        }
        dirty = true;
        return;
    }

    const uint8_t backRow = view == View::Settings ? 3 :
        view == View::DutyCycle ? kDutyCycleCount : kJumperCount;
    if (delta != 0) {
        const int32_t count = backRow + 1;
        cursor = (cursor + delta % count + count) % count;
        dirty = true;
    }
    if (back || (press && cursor == backRow)) {
        saveSettings();
        if (view == View::Settings) {
            view = View::Current;
        } else {
            cursor = view == View::DutyCycle ? 1 : 0;
            view = View::Settings;
        }
        dirty = true;
    } else if (press) {
        if (view == View::Address) {
            openJumpers ^= 1U << cursor;
        } else if (view == View::DutyCycle) {
            dutyCycle = cursor;
            saveSettings();
            view = View::Settings;
            cursor = 1;
        } else if (cursor == 0) {
            if (stopRadio()) {
                view = View::Address;
                cursor = 0;
            }
        } else if (cursor == 1) {
            if (stopRadio()) {
                view = View::DutyCycle;
                cursor = dutyCycle;
            }
        } else if (radioInUse()) {
            (void)stopRadio();
        } else {
            radioEnabled = true;
            refreshRequested = true;
            radioMessage = nullptr;
            serviceRadio();
        }
        dirty = true;
    }
}

void render()
{
    if (!dirty) {
        return;
    }

    board_prepare_display();
    gSubPageGfx.beginFrame();
    gSubPageGfx.fillScreen(kUiBg);
    const int16_t center = gSubPageGfx.width() / 2;

    if (view == View::Current || view == View::Target) {
        const bool editing = view == View::Target;
        const uint16_t temperatureColor = editing ? TFT_ORANGE : TFT_CYAN;
        drawPageHeader("Thermostat", temperatureColor);
        gSubPageGfx.setTextColor(temperatureColor, kUiBg);
        gSubPageGfx.drawCentreString(editing ? "Target temperature" : "Room temperature", center, 37, 2);
        char value[24];
        if (!editing && sampleError != nullptr) {
            snprintf(value, sizeof(value), "--.- C");
        } else {
            snprintf(value, sizeof(value), "%.1f C", editing ? target / 10.0f : roomC);
        }
        gSubPageGfx.drawCentreString(value, center, 62, 4);
        if (!editing && sampleError == nullptr) {
            snprintf(value, sizeof(value), "Humidity %.1f%% RH", roomHumidityRh);
            gSubPageGfx.drawCentreString(value, center, 95, 2);
        }
        gSubPageGfx.setTextColor(TFT_WHITE, kUiBg);
        const char* demand = radioEnabled ? (heatRequested ? "Heat request: ON" : "Heat request: OFF") :
            (heatRequested ? "Simulated heat demand: ON" : "Simulated heat demand: OFF");
        gSubPageGfx.drawCentreString(radioMessage != nullptr ? radioMessage :
            sampleError != nullptr ? sampleError : demand, center, 116, 1);
        drawPageFooter("TURN=target  PRESS=settings  USER=back");
    } else if (view == View::Settings) {
        drawPageHeader("Thermostat Settings", TFT_CYAN);
        char label[40];
        snprintf(label, sizeof(label), "Max duty cycle  %s", kDutyCycleLabels[dutyCycle]);
        drawRow("Channel (RF address)", 0, 33, 28);
        drawRow(label, 1, 69, 28);
        drawRow(radioEnabled ? "Radio TX  Enabled" : mayHaveRequestedHeat ? "Radio TX  Stopping" : "Radio TX  Disabled",
                2, 105, 28);
        if (radioMessage != nullptr) {
            gSubPageGfx.setTextColor(TFT_ORANGE, kUiBg);
            gSubPageGfx.drawString(radioMessage, 10, 139, 1);
        }
        drawPageFooter("TURN=select  PRESS=action  USER=back", cursor == 3);
    } else if (view == View::Address) {
        drawPageHeader("Channel / RF Address", TFT_CYAN);
        for (uint8_t i = 0; i < kJumperCount; ++i) {
            char label[28];
            snprintf(label, sizeof(label), "Jumper %u   %s", static_cast<unsigned>(i + 1),
                     (openJumpers & (1U << i)) ? "Open (0)" : "Connected (1)");
            drawRow(label, i, 30 + 24 * i, 20);
        }
        drawPageFooter("TURN=select  PRESS=toggle  USER=back", cursor == kJumperCount);
    } else {
        drawPageHeader("Max Duty Cycle", TFT_CYAN);
        for (uint8_t i = 0; i < kDutyCycleCount; ++i) {
            char label[24];
            snprintf(label, sizeof(label), "%s%s", kDutyCycleLabels[i], i == dutyCycle ? " (selected)" : "");
            drawRow(label, i, 27 + 17 * i, 15);
        }
        gSubPageGfx.setTextColor(kUiMuted, kUiBg);
        gSubPageGfx.drawString("UK: 1% duty-cycle option  |  25 mW ERP", 10, 135, 1);
        drawPageFooter("TURN=select  PRESS=save  USER=back", cursor == kDutyCycleCount);
    }

    board_spi_deselect_all();
    gSubPageGfx.endFrame();
    dirty = false;
}

void deinit()
{
    saveSettings();
}
}  // namespace page_thermostat
