#pragma once

#include "sht41.h"
#include "thermostat_mqtt.h"

namespace page_thermostat {
namespace {
enum class View : uint8_t { Current, Target, Settings, Address, DutyCycle, Mqtt };
enum class SendResult : uint8_t { NotAttempted, Sent, Failed };
enum class PendingTx : uint8_t { None, On, Off };

constexpr uint16_t kDefaultTarget = 200;
constexpr uint16_t kMinTarget = 50;
constexpr uint16_t kMaxTarget = 350;
constexpr int32_t kTargetStep = 5;
constexpr float kHalfSwingC = 0.5f;
constexpr uint32_t kSampleIntervalMs = 1000;
constexpr uint32_t kTargetDisplayMs = 5000;
constexpr uint32_t kTxNoticeMs = 2000;
constexpr uint8_t kJumperCount = 5;
constexpr uint8_t kDefaultOpenJumpers = page_salus::kThermostatOpenJumpers;
constexpr uint8_t kDefaultDutyCycle = 1;
constexpr uint32_t kRadioRetryIntervalMs = 60000;
constexpr uint32_t kRadioRefreshMs = 600000;
constexpr const char* kDutyCycleLabels[] = {"Off", "1%", "2%", "3%", "4%", "5%"};
constexpr uint8_t kDutyCycleCount = sizeof(kDutyCycleLabels) / sizeof(kDutyCycleLabels[0]);

struct TxNotice {
    const char* text;
    uint16_t color;
    uint32_t shownAtMs;
    bool shown;
};

View view = View::Current;
uint16_t target = kDefaultTarget;
uint16_t activeTarget = kDefaultTarget;
uint16_t savedTarget = kDefaultTarget;
uint8_t openJumpers = kDefaultOpenJumpers;
uint8_t savedOpenJumpers = kDefaultOpenJumpers;
uint8_t dutyCycle = kDefaultDutyCycle;
uint8_t savedDutyCycle = kDefaultDutyCycle;
bool radioEnabled = false;
bool savedRadioEnabled = false;
bool radioDetected = false;
bool mayHaveRequestedHeat = false;
bool lastRequestOn = false;
SendResult lastSend = SendResult::NotAttempted;
PendingTx pendingTx = PendingTx::None;
bool refreshRequested = false;
uint32_t lastRequestMs = 0;
const char* radioMessage = nullptr;
TxNotice txNotice{};
bool retryWaitNoticePending = false;
uint8_t cursor = 0;
int32_t encSnapshot = 0;
uint32_t lastSampleMs = 0;
uint32_t lastTargetInputMs = 0;
float roomC = 0.0f;
float roomHumidityRh = 0.0f;
const char* sampleError = nullptr;
bool heatRequested = false;
bool dirty = true;
bool mqttSaveError = false;
const char* mqttStatus = nullptr;

void flashTxNotice(const char* text, const uint16_t color)
{
    txNotice = {text, color, 0, false};
    dirty = true;
}

void showRadioDisabledNotice()
{
    flashTxNotice(heatRequested ? "TX ON blocked: radio disabled" : "TX OFF blocked: radio disabled", TFT_ORANGE);
}

void updateDemand()
{
    const bool wasRequested = heatRequested;
    if (sampleError != nullptr) {
        heatRequested = false;
    } else {
        const float targetC = activeTarget / 10.0f;
        if (roomC <= targetC - kHalfSwingC) {
            heatRequested = true;
        } else if (roomC >= targetC + kHalfSwingC) {
            heatRequested = false;
        }
    }
    if (heatRequested != wasRequested && !radioEnabled && !mayHaveRequestedHeat) {
        showRadioDisabledNotice();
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
        if (pendingTx != PendingTx::None) {
            pendingTx = PendingTx::None;
            radioMessage = nullptr;
            dirty = true;
        }
        return;
    }
    // A saved enable setting may resume after reboot. Wait for the first valid reading.
    if (lastSend == SendResult::NotAttempted && sampleError != nullptr) {
        return;
    }

    const bool requestOn = radioEnabled && heatRequested;
    const uint32_t now = millis();
    const uint32_t sinceAttempt = now - lastRequestMs;
    const bool sameRequest = requestOn == lastRequestOn;
    if (!refreshRequested && lastSend == SendResult::Sent && sameRequest && sinceAttempt < kRadioRefreshMs) {
        if (pendingTx != PendingTx::None) {
            pendingTx = PendingTx::None;
            radioMessage = nullptr;
            flashTxNotice("TX queue cleared", TFT_ORANGE);
        }
        return;
    }
    if (lastSend == SendResult::Failed && sameRequest && sinceAttempt < kRadioRetryIntervalMs) {
        if (retryWaitNoticePending && txNotice.text == nullptr) {
            flashTxNotice("TX held: waiting to retry", TFT_ORANGE);
            retryWaitNoticePending = false;
        }
        return;
    }

    const auto result = page_salus::sendThermostatHeatRequest(requestOn, openJumpers,
                                                            !requestOn && mayHaveRequestedHeat);
    if (result == page_cc1101::TxResult::BudgetFull) {
        const auto next = requestOn ? PendingTx::On : PendingTx::Off;
        if (next != pendingTx) {
            pendingTx = next;
            radioMessage = requestOn ? "TX ON queued" : "TX OFF queued";
            flashTxNotice(requestOn ? "TX ON held: airtime budget" : "TX OFF held: airtime budget", TFT_ORANGE);
        }
        return;
    }

    pendingTx = PendingTx::None;
    refreshRequested = false;
    lastRequestOn = requestOn;
    lastRequestMs = now;
    const bool sent = result == page_cc1101::TxResult::Sent;
    radioDetected = result != page_cc1101::TxResult::RadioUnavailable;
    lastSend = sent ? SendResult::Sent : SendResult::Failed;
    mayHaveRequestedHeat = requestOn || (mayHaveRequestedHeat && !sent);
    radioMessage = sent ? nullptr : requestOn ? "ON send failed" : "OFF send failed; retry pending";
    retryWaitNoticePending = !sent;
    if (sent) {
        flashTxNotice(requestOn ? "TX ON sent" : "TX OFF sent", TFT_GREEN);
    } else {
        flashTxNotice(requestOn ? "TX ON failed" : "TX OFF failed", TFT_ORANGE);
    }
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
    if (radioEnabled != savedRadioEnabled && gPrefs.putBool("thermoTx", radioEnabled) != 0) {
        savedRadioEnabled = radioEnabled;
    }
}

bool stopRadio()
{
    radioEnabled = false;
    saveSettings();
    serviceRadio();
    if (!mayHaveRequestedHeat) {
        radioMessage = nullptr;
    }
    return !mayHaveRequestedHeat;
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

void begin()
{
    const uint8_t stored = gPrefsReady ? gPrefs.getUChar("thermoDuty", kDefaultDutyCycle) : kDefaultDutyCycle;
    dutyCycle = stored < kDutyCycleCount ? stored : kDefaultDutyCycle;
    savedDutyCycle = dutyCycle;
    page_cc1101::setMaxDutyCycle(dutyCycle);
    if (gPrefsReady) {
        target = constrain(gPrefs.getUShort("thermoTarget", kDefaultTarget), kMinTarget, kMaxTarget);
        openJumpers = gPrefs.getUChar("thermoAddr", kDefaultOpenJumpers) & ((1U << kJumperCount) - 1U);
        radioEnabled = gPrefs.getBool("thermoTx", false);
        savedTarget = target;
        savedOpenJumpers = openJumpers;
        savedRadioEnabled = radioEnabled;
    }
    activeTarget = target;
    String reason;
    radioDetected = page_cc1101::probeHardware(reason);
    sample();
    thermostat_mqtt::begin();
}

void init()
{
    if (!radioEnabled && !mayHaveRequestedHeat) {
        String reason;
        radioDetected = page_cc1101::probeHardware(reason);
    }
    view = View::Current;
    cursor = 0;
    encSnapshot = g.encRaw;
    txNotice = {};
    dirty = true;
}

void tick()
{
    if (txNotice.shown && millis() - txNotice.shownAtMs >= kTxNoticeMs) {
        txNotice = {};
        dirty = true;
    }
    if (millis() - lastSampleMs >= kSampleIntervalMs) {
        sample();
    }
    serviceRadio();
    thermostat_mqtt::tick(roomC, roomHumidityRh, sampleError == nullptr);
    const char* status = thermostat_mqtt::status();
    if (status != mqttStatus) {
        mqttStatus = status;
        if (view == View::Mqtt) {
            dirty = true;
        }
    }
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
            requestExitSubPage();
            return;
        }
        if (press) {
            if (view == View::Target) {
                // Leaving the target screen for settings discards the
                // uncommitted edit; the stored target stays in force.
                target = activeTarget;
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
            const bool changed = target != activeTarget;
            activeTarget = target;
            saveSettings();
            updateDemand();
            refreshRequested |= changed;
            if (changed && !radioEnabled && !mayHaveRequestedHeat) {
                showRadioDisabledNotice();
            }
            view = View::Current;
        } else {
            return;
        }
        dirty = true;
        return;
    }

    const uint8_t backRow = view == View::Settings ? 4 : view == View::Mqtt ? 2 :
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
            if (view == View::Mqtt) {
                thermostat_mqtt::resetInput();
            }
            cursor = view == View::Mqtt ? 3 : view == View::DutyCycle ? 1 : 0;
            view = View::Settings;
        }
        dirty = true;
    } else if (press) {
        if (view == View::Mqtt) {
            if (cursor == 0) {
                mqttSaveError = !thermostat_mqtt::toggle();
            } else {
                thermostat_mqtt::handleLine("mqtt setup");
            }
        } else if (view == View::Address) {
            openJumpers ^= 1U << cursor;
        } else if (view == View::DutyCycle) {
            dutyCycle = cursor;
            page_cc1101::setMaxDutyCycle(dutyCycle);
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
        } else if (cursor == 3) {
            view = View::Mqtt;
            cursor = 0;
            mqttSaveError = false;
        } else if (radioInUse()) {
            (void)stopRadio();
        } else {
            radioEnabled = true;
            refreshRequested = true;
            radioMessage = nullptr;
            saveSettings();
            serviceRadio();
        }
        dirty = true;
    }
    if (view == View::Mqtt && thermostat_mqtt::pollSerial()) {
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
    const int16_t width = gSubPageGfx.width();
    gSubPageGfx.fillRect(0, 0, width, gSubPageGfx.height(), kUiBg);
    const int16_t center = width / 2;

    if (view == View::Current || view == View::Target) {
        const bool editing = view == View::Target;
        const bool showSensorError = !editing && sampleError != nullptr;
        const uint16_t temperatureColor = editing || showSensorError ? TFT_ORANGE : TFT_CYAN;
        drawPageHeader("Thermostat", temperatureColor);
        gSubPageGfx.setTextColor(temperatureColor, kUiBg);
        gSubPageGfx.drawCentreString(editing ? "Target temperature" : "Room temperature", center, 37, 2);
        char value[24];
        if (showSensorError) {
            snprintf(value, sizeof(value), "--.- C");
        } else {
            snprintf(value, sizeof(value), "%.1f C", editing ? target / 10.0f : roomC);
        }
        gSubPageGfx.drawCentreString(value, center, 62, 4);
        if (showSensorError) {
            gSubPageGfx.drawCentreString(sampleError, center, 95, 2);
        } else if (!editing) {
            snprintf(value, sizeof(value), "Humidity %.1f%% RH", roomHumidityRh);
            gSubPageGfx.drawCentreString(value, center, 95, 2);
        }
        gSubPageGfx.setTextColor(TFT_WHITE, kUiBg);
        const char* demand = radioEnabled ? (heatRequested ? "Heat request: ON" : "Heat request: OFF") :
            (heatRequested ? "Simulated heat demand: ON" : "Simulated heat demand: OFF");
        if (radioMessage != nullptr || !showSensorError) {
            gSubPageGfx.drawCentreString(radioMessage != nullptr ? radioMessage :
                sampleError != nullptr ? sampleError : demand, center, 116, 1);
        }
        if (!editing && !radioDetected) {
            gSubPageGfx.setTextColor(TFT_ORANGE, kUiBg);
            gSubPageGfx.drawCentreString("CC1101 not detected", center, 134, 1);
        } else if (txNotice.text != nullptr) {
            if (!txNotice.shown) {
                txNotice.shownAtMs = millis();
                txNotice.shown = true;
            }
            gSubPageGfx.setTextColor(txNotice.color, kUiBg);
            gSubPageGfx.drawCentreString(txNotice.text, center, 134, 1);
        }
        drawPageFooter("TURN=target  PRESS=settings  USER=back");
    } else if (view == View::Settings) {
        drawPageHeader("Thermostat Settings", TFT_CYAN);
        char label[40];
        snprintf(label, sizeof(label), "Max duty cycle  %s", kDutyCycleLabels[dutyCycle]);
        drawRow("Channel (RF address)", 0, 30, 23);
        drawRow(label, 1, 57, 23);
        const char* radioLabel = radioEnabled
            ? (lastSend == SendResult::NotAttempted && sampleError != nullptr ? "Radio TX  Waiting for sensor" : "Radio TX  Enabled")
            : (mayHaveRequestedHeat ? "Radio TX  Stopping" : "Radio TX  Disabled");
        drawRow(radioLabel, 2, 84, 23);
        drawRow("MQTT settings", 3, 111, 23);
        if (radioMessage != nullptr) {
            gSubPageGfx.setTextColor(TFT_ORANGE, kUiBg);
            gSubPageGfx.drawString(radioMessage, 10, 139, 1);
        }
        drawPageFooter("TURN=select  PRESS=action  USER=back", cursor == 4);
    } else if (view == View::Mqtt) {
        drawPageHeader("MQTT Settings", TFT_CYAN);
        drawRow(thermostat_mqtt::settings.enabled ? "Publishing: Enabled" : "Publishing: Disabled", 0, 30, 22);
        drawRow("Configure broker via USB", 1, 56, 22);
        gSubPageGfx.setTextColor(mqttSaveError ? TFT_ORANGE : TFT_CYAN, kUiBg);
        gSubPageGfx.drawString(mqttSaveError ? "Could not save MQTT settings" : thermostat_mqtt::status(),
                               10, 86, 2);
        gSubPageGfx.setTextColor(TFT_WHITE, kUiBg);
        const String broker = thermostat_mqtt::settings.uri;
        if (broker.length()) {
            gSubPageGfx.drawString(broker.length() > 46 ? broker.substring(0, 43) + "..." : broker, 10, 111, 1);
        }
        const String prefix = thermostat_mqtt::topicPrefix();
        gSubPageGfx.drawString(prefix.length() > 46 ? prefix.substring(0, 43) + "..." : prefix, 10, 127, 1);
        drawPageFooter("TURN=select  PRESS=action  USER=back", cursor == 2);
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
    target = activeTarget;
    saveSettings();
    txNotice = {};
    thermostat_mqtt::resetInput();
}
}  // namespace page_thermostat
