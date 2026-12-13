#pragma once

#include "sht41.h"
#include "mqtt_settings_ui.h"
#include "time_sync.h"
#include "temperature_log.h"
#include "log_graph.h"

namespace page_thermostat {
namespace {
enum class View : uint8_t { Current, Settings, Address, DutyCycle, Wifi, Mqtt, Screen, Units, Time, Timed, TimedWindow, TimedDays, Log };
enum class SendResult : uint8_t { NotAttempted, Sent, Failed };
enum class PendingTx : uint8_t { None, On, Off };
enum SettingsRow : uint8_t {
    kWifiRow, kMqttRow, kRadioRow, kAddressRow, kDutyRow, kScreenRow, kUnitsRow, kTimeRow, kHardwareRow,
    kTimedRow, kTemperatureLogRow, kHumidityLogRow, kBackRow,
};

enum TemperatureUnit : uint8_t { kCelsius, kFahrenheit, kKelvin, kUnitCount };
constexpr const char* kUnitNames[kUnitCount] = {"Celsius (C)", "Fahrenheit (F)", "Kelvin (K)"};
constexpr const char* kUnitSymbols[kUnitCount] = {"C", "F", "K"};
constexpr char kUnitKey[] = "thermoUnits";
uint8_t temperatureUnit = kCelsius;
uint8_t savedTemperatureUnit = kCelsius;

constexpr float kUnitScale[kUnitCount] = {1.0f, 1.8f, 1.0f};
constexpr float kUnitOffset[kUnitCount] = {0.0f, 32.0f, 273.15f};

float displayTemperature(const float celsius)
{
    return celsius * kUnitScale[temperatureUnit] + kUnitOffset[temperatureUnit];
}

int32_t targetFromDisplay(const float value)
{
    return lroundf((value - kUnitOffset[temperatureUnit]) * 10.0f / kUnitScale[temperatureUnit]);
}

int32_t nearestHalfUnit(const float value)
{
    return lroundf(value * 2.0f);
}

float displayDialTarget(const uint16_t celsiusTenths)
{
    const float value = displayTemperature(celsiusTenths / 10.0f);
    const float halfUnit = nearestHalfUnit(value) / 2.0f;
    // Show the half-unit setpoint if it rounds back to the stored Celsius value.
    return targetFromDisplay(halfUnit) == celsiusTenths ? halfUnit : value;
}

constexpr uint16_t kDefaultTarget = 200;
constexpr uint16_t kMinTarget = 50;
constexpr uint16_t kMaxTarget = 350;
constexpr int32_t kTargetStep = 5;
constexpr float kHalfSwingC = 0.5f;
constexpr uint32_t kSampleIntervalMs = 1000;
constexpr uint32_t kSampleTimeoutMs = 3 * kSampleIntervalMs;
constexpr uint32_t kTargetDisplayMs = 5000;
constexpr uint32_t kTxNoticeMs = 2000;
constexpr uint8_t kJumperCount = 5;
constexpr uint8_t kDefaultOpenJumpers = salus_tx::kThermostatOpenJumpers;
constexpr uint8_t kDefaultDutyCycle = 1;
constexpr uint32_t kRadioRetryIntervalMs = 60000;
constexpr uint32_t kOffRetryIntervalMs = 5000;
constexpr uint8_t kNoHeatAddress = 0xFF;
constexpr char kHeatAddressKey[] = "thermoHeatAddr";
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
uint16_t generalTarget = kDefaultTarget;
uint16_t savedTarget = kDefaultTarget;
uint8_t openJumpers = kDefaultOpenJumpers;
uint8_t savedOpenJumpers = kDefaultOpenJumpers;
uint8_t dutyCycle = kDefaultDutyCycle;
uint8_t savedDutyCycle = kDefaultDutyCycle;
bool radioEnabled = false;
bool savedRadioEnabled = false;
bool radioDetected = false;
bool mayHaveRequestedHeat = false;
bool offRequired = false;
bool heatWatchdogReady = false;
uint8_t savedHeatAddress = kNoHeatAddress;
bool heatRetryWaiting = false;
uint32_t heatFailedAtMs = 0;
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
bool targetFocused = false;
float roomC = 0.0f;
float roomHumidityRh = 0.0f;
const char* sampleError = nullptr;
bool heatRequested = false;
thermostat_mqtt::HeatSignal lastSentHeat = thermostat_mqtt::HeatSignal::Unknown;
bool dirty = true;
const char* mqttStatus = nullptr;
uint32_t lastTimeRedrawMs = 0;
const char* timeMenuError = nullptr;
RotaryTextEditor ntpServerEditor;
constexpr uint8_t kPrimaryNtpRow = 2;
constexpr uint8_t kFallbackNtpRow = 3;
constexpr uint8_t kSyncNowRow = 4;
constexpr uint8_t kTimeBackRow = 5;

enum TimedField : uint8_t {
    kTimedEnabled, kStartHour, kStartMinute, kEndHour, kEndMinute, kTimedTarget, kTimedFieldCount,
};

constexpr const char* kTimedKeys[] = {"thermoTimed1", "thermoTimed2", "thermoTimed3", "thermoTimed4"};
constexpr uint8_t kTimedWindowCount = sizeof(kTimedKeys) / sizeof(kTimedKeys[0]);
constexpr uint16_t kTimedMin[] = {0, 0, 0, 0, 0, kMinTarget};
constexpr uint16_t kTimedMax[] = {1, 23, 59, 23, 59, kMaxTarget};
constexpr const char* kTimedLabels[] = {"Enabled", "Start hour", "Start minute", "End hour", "End minute", "Target"};
constexpr uint8_t kTimedDaysRow = kTimedFieldCount;
constexpr uint8_t kTimedSaveRow = kTimedDaysRow + 1;
constexpr uint8_t kTimedBackRow = kTimedSaveRow + 1;
constexpr const char* kTimedDayLabels[] = {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};
constexpr uint8_t kWeekdayCount = sizeof(kTimedDayLabels) / sizeof(kTimedDayLabels[0]);
constexpr uint16_t kAllWeekdays = (1U << kWeekdayCount) - 1;

struct TimedWindow {
    uint16_t fields[kTimedFieldCount] = {0, 0, 0, 0, 0, kDefaultTarget};
    uint16_t weekdays = kAllWeekdays;
};

TimedWindow timedWindows[kTimedWindowCount];
TimedWindow timedDraft;
uint8_t timedWindowIndex = 0;
bool editingTimedField = false;
uint16_t timedFieldBeforeEdit = 0;
bool timedSaveFailed = false;
bool timedTargetEdited = false;
constexpr uint8_t kNoTimedWindow = kTimedWindowCount;
uint8_t activeTimedWindow = kNoTimedWindow;

const char* saveNtpServer(const char* value)
{
    return time_sync::saveServer(cursor == kFallbackNtpRow, value);
}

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
    if (view == View::Current) {
        dirty = true;
    }
}

bool saveHeatAddress(const uint8_t address)
{
    if (savedHeatAddress == address) {
        return true;
    }
    if (!gPrefsReady || gPrefs.putUChar(kHeatAddressKey, address) != sizeof(address)) {
        return false;
    }
    savedHeatAddress = address;
    return true;
}

void queueRadioRequest(const bool requestOn)
{
    const auto next = requestOn ? PendingTx::On : PendingTx::Off;
    if (next != pendingTx) {
        pendingTx = next;
        radioMessage = requestOn ? "TX ON queued" : "TX OFF queued";
        flashTxNotice(requestOn ? "TX ON held: airtime budget" : "TX OFF held: airtime budget", TFT_ORANGE);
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
    const uint32_t now = millis();
    const bool safeToHeat = radioEnabled && heatRequested && sampleError == nullptr &&
                            now - lastSampleMs < kSampleTimeoutMs && heatWatchdogReady;
    offRequired |= mayHaveRequestedHeat && !safeToHeat;
    const bool requestOn = safeToHeat && !offRequired;
    if (requestOn && heatRetryWaiting && now - heatFailedAtMs < kRadioRetryIntervalMs) {
        return;
    }
    const uint32_t sinceAttempt = now - lastRequestMs;
    const bool sameRequest = requestOn == lastRequestOn;
    if (!offRequired && !refreshRequested && lastSend == SendResult::Sent &&
        sameRequest && sinceAttempt < kRadioRefreshMs) {
        if (pendingTx != PendingTx::None) {
            pendingTx = PendingTx::None;
            radioMessage = nullptr;
            flashTxNotice("TX queue cleared", TFT_ORANGE);
        }
        return;
    }
    if (lastSend == SendResult::Failed && sameRequest &&
        sinceAttempt < (offRequired ? kOffRetryIntervalMs : kRadioRetryIntervalMs)) {
        if (retryWaitNoticePending && txNotice.text == nullptr) {
            flashTxNotice("TX held: waiting to retry", TFT_ORANGE);
            retryWaitNoticePending = false;
        }
        return;
    }

    if (requestOn && savedHeatAddress != openJumpers) {
        if (!salus_tx::hasHeatAirtime()) {
            queueRadioRequest(true);
            return;
        }
        // A reset can happen during the burst, so record the address before sending any ON frame.
        if (!saveHeatAddress(openJumpers)) {
            radioMessage = "TX ON blocked: could not save recovery address";
            flashTxNotice(radioMessage, TFT_ORANGE);
            lastSend = SendResult::Failed;
            lastRequestOn = true;
            lastRequestMs = now;
            return;
        }
    }
    const uint8_t address = savedHeatAddress == kNoHeatAddress ? openJumpers : savedHeatAddress;
    const auto result = salus_tx::sendThermostatHeatRequest(requestOn, address, offRequired);
    if (result == page_cc1101::TxResult::BudgetFull) {
        queueRadioRequest(requestOn);
        return;
    }

    pendingTx = PendingTx::None;
    refreshRequested = false;
    lastRequestOn = requestOn;
    lastRequestMs = now;
    const bool sent = result == page_cc1101::TxResult::Sent;
    if (sent) {
        page_ws2812::flashHeatSignal(requestOn);
    }
    radioDetected = result != page_cc1101::TxResult::RadioUnavailable;
    lastSend = sent ? SendResult::Sent : SendResult::Failed;
    if (requestOn) {
        mayHaveRequestedHeat = true;
        heatRetryWaiting = !sent;
        heatFailedAtMs = now;
        offRequired |= !sent;
    } else if (sent) {
        if (saveHeatAddress(kNoHeatAddress)) {
            mayHaveRequestedHeat = false;
            offRequired = false;
        } else {
            // Keep ON inhibited and retry clearing the recovery marker after another OFF burst.
            lastSend = SendResult::Failed;
            radioMessage = "TX OFF sent; recovery state not saved";
            flashTxNotice(radioMessage, TFT_ORANGE);
            return;
        }
    }
    radioMessage = sent ? nullptr : requestOn ? "ON send failed" : "OFF send failed; retry pending";
    retryWaitNoticePending = !sent;
    if (sent) {
        lastSentHeat = requestOn ? thermostat_mqtt::HeatSignal::On : thermostat_mqtt::HeatSignal::Off;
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
    if (temperatureUnit != savedTemperatureUnit && gPrefs.putUChar(kUnitKey, temperatureUnit) != 0) {
        savedTemperatureUnit = temperatureUnit;
    }
    if (generalTarget != savedTarget && gPrefs.putUShort("thermoTarget", generalTarget) != 0) {
        savedTarget = generalTarget;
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

uint8_t matchingTimedWindow()
{
    const time_t now = time_sync::unixTime();
    static time_t lastTime = 0;
    static int minute = -1;
    static int weekday = 0;
    if (now != lastTime) {
        lastTime = now;
        struct tm local{};
        minute = -1;
        if (now != 0 && localtime_r(&now, &local)) {
            minute = local.tm_hour * 60 + local.tm_min;
            weekday = (local.tm_wday + 6) % kWeekdayCount;  // Monday is bit zero.
        }
    }
    if (minute < 0) {
        return kNoTimedWindow;
    }
    for (uint8_t i = 0; i < kTimedWindowCount; ++i) {
        const auto& fields = timedWindows[i].fields;
        const int start = fields[kStartHour] * 60 + fields[kStartMinute];
        const int end = fields[kEndHour] * 60 + fields[kEndMinute];
        const bool inWindow = start <= end ? minute >= start && minute < end
                                          : minute >= start || minute < end;
        // The early-morning part of an overnight window belongs to its start day.
        const int startDay = start > end && minute < end ? (weekday + 6) % kWeekdayCount : weekday;
        const bool dayEnabled = (timedWindows[i].weekdays & (1U << startDay)) != 0;
        if (fields[kTimedEnabled] && inWindow && dayEnabled) {
            return i;
        }
    }
    return kNoTimedWindow;
}

bool saveTimedWindow(const uint8_t index, const TimedWindow& window)
{
    return gPrefsReady && gPrefs.putBytes(kTimedKeys[index], &window, sizeof(window)) == sizeof(window);
}

void storeTarget(const uint16_t value)
{
    if (activeTimedWindow == kNoTimedWindow) {
        generalTarget = value;
        saveSettings();
        return;
    }
    auto& window = timedWindows[activeTimedWindow];
    if (window.fields[kTimedTarget] == value) {
        return;
    }
    window.fields[kTimedTarget] = value;
    if (!saveTimedWindow(activeTimedWindow, window)) {
        Serial.println(F("[Thermostat] Could not save timed target."));
    }
    if ((view == View::TimedWindow || view == View::TimedDays) &&
        timedWindowIndex == activeTimedWindow && !timedTargetEdited) {
        if (editingTimedField && cursor == kTimedTarget) {
            timedFieldBeforeEdit = value;
        } else {
            timedDraft.fields[kTimedTarget] = value;
        }
        dirty = true;
    }
}

void refreshTarget()
{
    const uint8_t window = matchingTimedWindow();
    if (window != activeTimedWindow) {
        if (targetFocused && target != activeTarget) {
            storeTarget(target);
        }
        activeTimedWindow = window;
        targetFocused = false;
        dirty = true;
    }
    const uint16_t effectiveTarget = window == kNoTimedWindow ? generalTarget
                                                             : timedWindows[window].fields[kTimedTarget];
    if (!targetFocused) {
        target = effectiveTarget;
    }
    if (effectiveTarget == activeTarget) {
        return;
    }
    activeTarget = effectiveTarget;
    updateDemand();
    refreshRequested = true;
    dirty = true;
    if (!radioEnabled && !mayHaveRequestedHeat) {
        showRadioDisabledNotice();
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

void updateTimedMenu(const int32_t delta, const bool press, const bool back)
{
    if (editingTimedField) {
        if (delta != 0) {
            auto& value = timedDraft.fields[cursor];
            if (cursor >= kStartHour && cursor <= kEndMinute) {
                const int32_t count = kTimedMax[cursor] + 1;
                value = (value + delta % count + count) % count;
            } else {
                const uint16_t step = cursor == kTimedTarget ? kTargetStep : 1;
                value = constrain(value + constrain(delta, -60, 60) * step,
                                  kTimedMin[cursor], kTimedMax[cursor]);
            }
            dirty = true;
        }
        if (press || back) {
            if (back) {
                // Cancel edits to this field only.
                timedDraft.fields[cursor] = timedFieldBeforeEdit;
            } else if (cursor == kTimedTarget && timedDraft.fields[cursor] != timedFieldBeforeEdit) {
                timedTargetEdited = true;
            }
            editingTimedField = false;
            dirty = true;
        }
        return;
    }

    const uint8_t backRow = view == View::Timed ? kTimedWindowCount :
                            view == View::TimedDays ? kWeekdayCount : kTimedBackRow;
    if (delta != 0) {
        const int32_t count = backRow + 1;
        cursor = (cursor + delta % count + count) % count;
        dirty = true;
    }
    if (back || (press && cursor == backRow)) {
        if (view == View::Timed) {
            view = View::Settings;
            cursor = kTimedRow;
        } else if (view == View::TimedDays) {
            view = View::TimedWindow;
            cursor = kTimedDaysRow;
        } else {
            view = View::Timed;
            cursor = timedWindowIndex;
        }
        dirty = true;
    } else if (press) {
        if (view == View::Timed) {
            timedWindowIndex = cursor;
            timedDraft = timedWindows[cursor];
            timedTargetEdited = false;
            timedSaveFailed = false;
            cursor = 0;
            view = View::TimedWindow;
        } else if (view == View::TimedDays) {
            timedDraft.weekdays ^= 1U << cursor;
        } else if (cursor == kTimedDaysRow) {
            view = View::TimedDays;
            cursor = 0;
        } else if (cursor == kTimedSaveRow) {
            timedSaveFailed = !saveTimedWindow(timedWindowIndex, timedDraft);
            if (!timedSaveFailed) {
                timedWindows[timedWindowIndex] = timedDraft;
                view = View::Timed;
                cursor = timedWindowIndex;
            }
        } else {
            timedFieldBeforeEdit = timedDraft.fields[cursor];
            editingTimedField = true;
        }
        dirty = true;
    }
}

void drawTimedMenu()
{
    char label[40];
    if (view == View::Timed) {
        drawPageHeader("Timed");
        for (uint8_t i = 0; i < kTimedWindowCount; ++i) {
            const char* status = i == activeTimedWindow ? "Active" :
                                 timedWindows[i].fields[kTimedEnabled] ? "Enabled" : "Disabled";
            snprintf(label, sizeof(label), "Window %u   %s", static_cast<unsigned>(i + 1), status);
            drawRow(label, i, 30 + i * 25, 20);
        }
        drawPageFooter("TURN=select  PRESS=open  USER=back", cursor == kTimedWindowCount);
        return;
    }

    if (view == View::TimedDays) {
        drawPageHeader("Days of the Week");
        for (uint8_t day = 0; day < kWeekdayCount; ++day) {
            snprintf(label, sizeof(label), "%s: %s", kTimedDayLabels[day],
                     (timedDraft.weekdays & (1U << day)) ? "Enabled" : "Disabled");
            drawRow(label, day, 25 + day * 16, 14);
        }
        drawPageFooter("TURN=select  PRESS=toggle  USER=back", cursor == kWeekdayCount);
        return;
    }

    snprintf(label, sizeof(label), "Timed Window %u", static_cast<unsigned>(timedWindowIndex + 1));
    drawPageHeader(label);
    for (uint8_t field = 0; field < kTimedFieldCount; ++field) {
        const uint16_t value = timedDraft.fields[field];
        if (field == kTimedEnabled) {
            snprintf(label, sizeof(label), "Status: %s", value ? "Enabled" : "Disabled");
        } else if (field == kTimedTarget) {
            snprintf(label, sizeof(label), "%s: %.1f %s", kTimedLabels[field],
                     displayTemperature(value / 10.0f), kUnitSymbols[temperatureUnit]);
        } else {
            snprintf(label, sizeof(label), "%s: %02u", kTimedLabels[field], static_cast<unsigned>(value));
        }
        drawRow(label, field, 25 + field * 14, 13);
    }
    drawRow("Days of the Week", kTimedDaysRow, 25 + kTimedDaysRow * 14, 13);
    drawRow("Save", kTimedSaveRow, 25 + kTimedSaveRow * 14, 13);
    if (timedSaveFailed) {
        gSubPageGfx.setTextColor(TFT_ORANGE, kUiBg);
        gSubPageGfx.drawString("Could not save timed window", 10, 138, 1);
    }
    drawPageFooter(editingTimedField ? "TURN=adjust  PRESS=done  USER=cancel" : "TURN=select  PRESS=edit  USER=back",
                   cursor == kTimedBackRow);
}

void drawReading(const char* label, const float value, const bool valid,
                 const int16_t centerX, const uint16_t color)
{
    gSubPageGfx.setTextColor(kUiMuted, kUiBg);
    gSubPageGfx.drawCentreString(label, centerX, 30, 2);
    char reading[16] = "--.-";
    if (valid) {
        snprintf(reading, sizeof(reading), "%.1f", value);
    }
    // Five-character readings such as 100.0 exceed one column in font 6.
    const uint8_t font = strlen(reading) <= 4 ? 6 : 4;
    static TFT_eSprite glyphs(nullptr);
    constexpr int16_t baseline = 97;
    glyphs.setColorDepth(1);
    if (!glyphs.created() && !glyphs.createSprite(128, 48)) {
        gSubPageGfx.setTextColor(color, kUiBg);
        gSubPageGfx.drawCentreString(reading, centerX, 71, 4);
        return;
    }
    glyphs.fillSprite(0);
    glyphs.setTextColor(1, 0);
    const int16_t sourceWidth = glyphs.drawString(reading, 0, 0, font);
    const int16_t sourceHeight = glyphs.fontHeight(font);
    const int16_t width = (sourceWidth * 9 + 5) / 10;
    const int16_t height = (sourceHeight * 9 + 5) / 10;
    const int16_t left = centerX - width / 2;
    for (int16_t y = 0; y < height; ++y) {
        const int16_t sourceY = y * sourceHeight / height;
        int16_t start = -1;
        for (int16_t x = 0; x <= width; ++x) {
            if (x < width && glyphs.readPixelValue(x * sourceWidth / width, sourceY) == 1) {
                if (start < 0) {
                    start = x;
                }
            } else if (start >= 0) {
                gSubPageGfx.drawFastHLine(left + start, baseline - height + y, x - start, color);
                start = -1;
            }
        }
    }
}

void drawReadings(const int16_t width)
{
    const int16_t center = width / 2;
    const bool showSensorError = sampleError != nullptr;
    const uint16_t currentColor = heatRequested || showSensorError ? TFT_ORANGE : TFT_CYAN;
    drawPageHeader("Thermostat");
    const time_t now = time_sync::unixTime();
    struct tm local{};
    char clock[6];
    if (now != 0 && localtime_r(&now, &local) && strftime(clock, sizeof(clock), "%H:%M", &local) != 0) {
        gSubPageGfx.drawRightString(clock, width - kMargin, 5, 2);
    }

    const int16_t roomX = width / 6;
    const int16_t humidityX = width - roomX;
    char label[16];
    const char* unit = kUnitSymbols[temperatureUnit];
    snprintf(label, sizeof(label), "Room (%s)", unit);
    drawReading(label, displayTemperature(roomC), !showSensorError, roomX, currentColor);
    snprintf(label, sizeof(label), "Target (%s)", unit);
    drawReading(label, displayDialTarget(target), true, center, TFT_GREEN);
    drawReading("Humidity (% RH)", roomHumidityRh, !showSensorError, humidityX, currentColor);
    if (targetFocused) {
        gSubPageGfx.drawFastHLine(center - 27, 99, 54, TFT_GREEN);
    }

    gSubPageGfx.setTextColor(TFT_WHITE, kUiBg);
    const char* demand = radioEnabled ? (heatRequested ? "Heat request: ON" : "Heat request: OFF") :
        (heatRequested ? "Simulated heat demand: ON" : "Simulated heat demand: OFF");
    gSubPageGfx.drawCentreString(demand, center, 115, 1);
    if (showSensorError) {
        gSubPageGfx.setTextColor(TFT_ORANGE, kUiBg);
        gSubPageGfx.drawCentreString(sampleError, center, 104, 1);
    }
    if (radioMessage != nullptr) {
        gSubPageGfx.setTextColor(TFT_WHITE, kUiBg);
        gSubPageGfx.drawCentreString(radioMessage, center, 127, 1);
    }
    if (!radioDetected) {
        gSubPageGfx.setTextColor(TFT_ORANGE, kUiBg);
        gSubPageGfx.drawCentreString("CC1101 not detected", center, 139, 1);
    } else if (txNotice.text != nullptr) {
        if (!txNotice.shown) {
            txNotice.shownAtMs = millis();
            txNotice.shown = true;
        }
        gSubPageGfx.setTextColor(txNotice.color, kUiBg);
        gSubPageGfx.drawCentreString(txNotice.text, center, 139, 1);
    }
    drawPageFooter(targetFocused ? "TURN=target  PRESS=settings  USER=cancel" : "TURN=target  PRESS=settings",
                   false, false);
}
}  // namespace

void begin(const bool watchdogReady)
{
    heatWatchdogReady = watchdogReady;
    const uint8_t stored = gPrefsReady ? gPrefs.getUChar("thermoDuty", kDefaultDutyCycle) : kDefaultDutyCycle;
    dutyCycle = stored < kDutyCycleCount ? stored : kDefaultDutyCycle;
    savedDutyCycle = dutyCycle;
    page_cc1101::setMaxDutyCycle(dutyCycle);
    if (gPrefsReady) {
        const uint8_t storedUnit = gPrefs.getUChar(kUnitKey, kCelsius);
        temperatureUnit = storedUnit < kUnitCount ? storedUnit : static_cast<uint8_t>(kCelsius);
        savedTemperatureUnit = temperatureUnit;
        target = constrain(gPrefs.getUShort("thermoTarget", kDefaultTarget), kMinTarget, kMaxTarget);
        openJumpers = gPrefs.getUChar("thermoAddr", kDefaultOpenJumpers) & ((1U << kJumperCount) - 1U);
        radioEnabled = gPrefs.getBool("thermoTx", false);
        const uint8_t storedHeatAddress = gPrefs.getUChar(kHeatAddressKey, kNoHeatAddress);
        if (storedHeatAddress < (1U << kJumperCount)) {
            savedHeatAddress = storedHeatAddress;
        }
        generalTarget = target;
        savedTarget = target;
        savedOpenJumpers = openJumpers;
        savedRadioEnabled = radioEnabled;
        for (uint8_t i = 0; i < kTimedWindowCount; ++i) {
            const char* key = kTimedKeys[i];
            if (!gPrefs.isKey(key)) {
                continue;
            }
            TimedWindow storedWindow;
            const size_t length = gPrefs.getBytesLength(key);
            // Older windows contain just the fields and inherit the all-days default.
            if ((length == sizeof(storedWindow.fields) || length == sizeof(storedWindow)) &&
                gPrefs.getBytes(key, &storedWindow, length) == length) {
                timedWindows[i].weekdays = storedWindow.weekdays & kAllWeekdays;
                for (uint8_t field = 0; field < kTimedFieldCount; ++field) {
                    timedWindows[i].fields[field] = constrain(storedWindow.fields[field],
                                                              kTimedMin[field], kTimedMax[field]);
                }
            }
        }
    }
    // Start with OFF for an enabled installation, including first boot after upgrading.
    mayHaveRequestedHeat = radioEnabled || savedHeatAddress != kNoHeatAddress;
    offRequired = mayHaveRequestedHeat;
    activeTarget = target;
    String reason;
    radioDetected = page_cc1101::probeHardware(reason);
    sample();
    thermostat_mqtt::begin();
    time_sync::begin();
}

void init()
{
    if (!radioEnabled && !mayHaveRequestedHeat) {
        String reason;
        radioDetected = page_cc1101::probeHardware(reason);
    }
    view = View::Current;
    targetFocused = false;
    cursor = 0;
    encSnapshot = g.encRaw;
    txNotice = {};
    dirty = true;
}

void tick()
{
    time_sync::tick();
    refreshTarget();
    if (view == View::Time && millis() - lastTimeRedrawMs >= 1000) {
        lastTimeRedrawMs = millis();
        dirty = true;
    }
    if (mayHaveRequestedHeat && millis() - lastSampleMs >= kSampleTimeoutMs) {
        offRequired = true;
    }
    if (txNotice.shown && millis() - txNotice.shownAtMs >= kTxNoticeMs) {
        txNotice = {};
        dirty = true;
    }
    if (millis() - lastSampleMs >= kSampleIntervalMs) {
        sample();
    }
    float remoteTarget;
    if (thermostat_mqtt::takeTargetCommand(remoteTarget)) {
        if (remoteTarget >= kMinTarget / 10.0f && remoteTarget <= kMaxTarget / 10.0f) {
            noteUserActivity();
            target = static_cast<uint16_t>(lroundf(remoteTarget * 10.0f / kTargetStep) * kTargetStep);
            storeTarget(target);
            refreshTarget();
            if (g.activePage == PageId::Thermostat && view == View::Current) {
                targetFocused = true;
                lastTargetInputMs = millis();
            }
            dirty = true;
        } else {
            Serial.println(F("[MQTT] Target rejected: outside thermostat range."));
        }
    }
    serviceRadio();
    temperature_log::tick(roomC, roomHumidityRh, sampleError == nullptr);
    if (view == View::Log) {
        dirty |= log_graph::tick();
    }
    thermostat_mqtt::tick(roomC, roomHumidityRh, sampleError == nullptr, lastSentHeat, activeTarget);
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
    if (view == View::Wifi) {
        if (page_wifi::update()) {
            page_wifi::deinit();
            encSnapshot = g.encRaw;
            view = View::Settings;
            cursor = kWifiRow;
            dirty = true;
        }
        return;
    }
    const int32_t delta = takeEncoderDelta(encSnapshot);
    const bool press = takeEncoderButton();
    const bool back = takeUserButton();

    if (view == View::Timed || view == View::TimedWindow || view == View::TimedDays) {
        updateTimedMenu(delta, press, back);
        return;
    }

    if (view == View::Log) {
        if (back) {
            view = View::Settings;
            dirty = true;
        } else if (delta != 0) {
            log_graph::changeRange(delta);
            dirty = true;
        }
        return;
    }

    if (view == View::Time && ntpServerEditor.active()) {
        dirty |= ntpServerEditor.update(delta, press, back, saveNtpServer);
        return;
    }
    if (view == View::Time) {
        temperature_log::pollSerial();
    }

    if (view == View::Current) {
        if (back || press) {
            if (targetFocused) {
                target = activeTarget;
                targetFocused = false;
                dirty = true;
            }
            if (press) {
                saveSettings();
                view = View::Settings;
                cursor = 0;
                dirty = true;
            }
        } else if (delta != 0) {
            const int32_t bounded = constrain(delta, -60, 60);
            const int32_t halfUnits = nearestHalfUnit(displayTemperature(target / 10.0f)) + bounded;
            target = constrain(targetFromDisplay(halfUnits / 2.0f), kMinTarget, kMaxTarget);
            targetFocused = true;
            lastTargetInputMs = millis();
            dirty = true;
        } else if (targetFocused && millis() - lastTargetInputMs >= kTargetDisplayMs) {
            if (target != activeTarget) {
                storeTarget(target);
            }
            targetFocused = false;
            refreshTarget();
            dirty = true;
        }
        return;
    }

    if (view == View::Mqtt) {
        if (mqtt_settings_ui::update(delta, press, back, dirty)) {
            view = View::Settings;
            cursor = kMqttRow;
            dirty = true;
        }
        return;
    }

    const uint8_t backRow = view == View::Settings ? kBackRow : view == View::Time ? kTimeBackRow : view == View::Screen ? 2 :
        view == View::Units ? static_cast<uint8_t>(kUnitCount) : view == View::DutyCycle ? kDutyCycleCount : kJumperCount;
    if (delta != 0) {
        const int32_t count = backRow + 1;
        cursor = (cursor + delta % count + count) % count;
        timeMenuError = nullptr;
        dirty = true;
    }
    if (back || (press && cursor == backRow)) {
        if (view == View::Time) {
            temperature_log::stopExport();
        }
        saveSettings();
        if (view == View::Settings) {
            view = View::Current;
        } else {
            cursor = view == View::Screen ? kScreenRow : view == View::Time ? kTimeRow :
                view == View::Units ? kUnitsRow : view == View::DutyCycle ? kDutyRow : kAddressRow;
            view = View::Settings;
        }
        dirty = true;
    } else if (press) {
        if (view == View::Screen) {
            cycleScreenSetting(cursor == 0);
        } else if (view == View::Units) {
            temperatureUnit = cursor;
            saveSettings();
            view = View::Settings;
            cursor = kUnitsRow;
        } else if (view == View::Time) {
            timeMenuError = nullptr;
            if (cursor == kPrimaryNtpRow || cursor == kFallbackNtpRow) {
                ntpServerEditor.start(time_sync::server(cursor == kFallbackNtpRow), time_sync::kServerCapacity - 1,
                                      "0123456789.abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-");
            } else if (cursor == kSyncNowRow) {
                if (!time_sync::requestSync()) {
                    timeMenuError = "Enable WiFi time sync first";
                }
            } else if (!(cursor == 0 ? time_sync::toggle() : time_sync::nextZone())) {
                timeMenuError = "Could not save time settings";
            }
        } else if (view == View::Address) {
            openJumpers ^= 1U << cursor;
        } else if (view == View::DutyCycle) {
            dutyCycle = cursor;
            page_cc1101::setMaxDutyCycle(dutyCycle);
            saveSettings();
            view = View::Settings;
            cursor = kDutyRow;
        } else {
            switch (cursor) {
                case kWifiRow:
                    view = View::Wifi;
                    page_wifi::init();
                    break;
                case kMqttRow:
                    view = View::Mqtt;
                    cursor = 0;
                    mqtt_settings_ui::init();
                    break;
                case kRadioRow:
                    if (radioInUse()) {
                        stopRadio();
                    } else {
                        radioEnabled = true;
                        refreshRequested = true;
                        radioMessage = nullptr;
                        saveSettings();
                        serviceRadio();
                    }
                    break;
                case kAddressRow:
                    if (stopRadio()) {
                        view = View::Address;
                        cursor = 0;
                    }
                    break;
                case kDutyRow:
                    if (stopRadio()) {
                        view = View::DutyCycle;
                        cursor = dutyCycle;
                    }
                    break;
                case kScreenRow:
                    view = View::Screen;
                    cursor = 0;
                    break;
                case kUnitsRow:
                    view = View::Units;
                    cursor = temperatureUnit;
                    break;
                case kTimeRow:
                    view = View::Time;
                    cursor = 0;
                    timeMenuError = nullptr;
                    break;
                case kTimedRow:
                    view = View::Timed;
                    cursor = 0;
                    editingTimedField = false;
                    break;
                case kHardwareRow:
                    enterHardwareTestMenu();
                    break;
                case kTemperatureLogRow:
                case kHumidityLogRow:
                    view = View::Log;
                    log_graph::begin(cursor == kHumidityLogRow);
                    break;
                default:
                    break;
            }
        }
        dirty = true;
    }
}

void render()
{
    if (view == View::Wifi) {
        page_wifi::render();
        return;
    }
    if (!dirty) {
        return;
    }

    board_prepare_display();
    gSubPageGfx.beginFrame();
    const int16_t width = gSubPageGfx.width();
    gSubPageGfx.fillRect(0, 0, width, gSubPageGfx.height(), kUiBg);
    const int16_t center = width / 2;

    if (view == View::Current) {
        drawReadings(width);
    } else if (view == View::Settings) {
        drawPageHeader("Thermostat Settings");
        char label[40];
        snprintf(label, sizeof(label), "Max duty cycle  %s", kDutyCycleLabels[dutyCycle]);
        const char* radioLabel = radioEnabled
            ? (lastSend == SendResult::NotAttempted && sampleError != nullptr ? "Radio TX  Waiting for sensor" : "Radio TX  Enabled")
            : (mayHaveRequestedHeat ? "Radio TX  Stopping" : "Radio TX  Disabled");
        char unitsLabel[20];
        snprintf(unitsLabel, sizeof(unitsLabel), "Units  %s", kUnitSymbols[temperatureUnit]);
        const char* const labels[kBackRow] = {"WiFi settings", "MQTT settings", radioLabel,
                                "Channel (RF address)", label, "Screen", unitsLabel, "Time", "Hardware test",
                                "Timed", "Temperature log", "Humidity log"};
        for (uint8_t row = 0; row < kBackRow; ++row) {
            drawRow(labels[row], row, 24 + row * 10, 9);
        }
        if (radioMessage != nullptr) {
            gSubPageGfx.setTextColor(TFT_ORANGE, kUiBg);
            gSubPageGfx.drawString(radioMessage, 10, 144, 1);
        }
        drawPageFooter("TURN=select  PRESS=action  USER=back", cursor == kBackRow);
    } else if (view == View::Timed || view == View::TimedWindow || view == View::TimedDays) {
        drawTimedMenu();
    } else if (view == View::Log) {
        log_graph::draw(displayTemperature, kUnitSymbols[temperatureUnit]);
    } else if (view == View::Units) {
        drawPageHeader("Temperature Units");
        for (uint8_t i = 0; i < kUnitCount; ++i) {
            char label[32];
            snprintf(label, sizeof(label), "%s%s", kUnitNames[i], i == temperatureUnit ? " (selected)" : "");
            drawRow(label, i, 30 + i * 25, 20);
        }
        drawPageFooter("TURN=select  PRESS=save  USER=back", cursor == kUnitCount);
    } else if (view == View::Screen) {
        drawPageHeader("Screen");
        const String delayLabel = String("Dim after: ") + autoDimTimeoutLabel();
        const unsigned level = kDimLevels[gSettings.dimLevel];
        const String levelLabel = String("Dim brightness: ") + ((100U * level + kBacklightFull / 2) / kBacklightFull) + "%";
        drawRow(delayLabel.c_str(), 0, 38, 28);
        drawRow(levelLabel.c_str(), 1, 74, 28);
        gSubPageGfx.setTextColor(kUiMuted, kUiBg);
        gSubPageGfx.drawString("Turn the dial or press a button to brighten", 10, 122, 1);
        drawPageFooter("TURN=select  PRESS=change  USER=back", cursor == 2);
    } else if (view == View::Time) {
        if (ntpServerEditor.active()) {
            const bool fallback = cursor == kFallbackNtpRow;
            ntpServerEditor.draw(fallback ? "Fallback NTP server" : "Primary NTP server",
                                 fallback ? "Leave empty to disable fallback" : "Hostname or IPv4 address", false);
        } else {
            drawPageHeader("Time");
            char clock[48];
            gSubPageGfx.setTextColor(TFT_CYAN, kUiBg);
            gSubPageGfx.drawCentreString(time_sync::formatLocalTime(clock, sizeof(clock)) ? clock : "Time not set",
                                         center, 28, 2);
            drawRow(time_sync::isEnabled() ? "WiFi time sync: On" : "WiFi time sync: Off", 0, 48, 15);
            const String zoneLabel = String("Time zone: ") + time_sync::zoneName();
            drawRow(zoneLabel.c_str(), 1, 65, 15);
            const char* fallback = time_sync::server(true);
            char serverLabel[48];
            snprintf(serverLabel, sizeof(serverLabel), "Primary NTP: %.32s", time_sync::server(false));
            drawRow(serverLabel, kPrimaryNtpRow, 82, 15);
            snprintf(serverLabel, sizeof(serverLabel), "Fallback NTP: %.32s", fallback[0] ? fallback : "Off");
            drawRow(serverLabel, kFallbackNtpRow, 99, 15);
            drawRow("Sync now", kSyncNowRow, 116, 15);
            gSubPageGfx.setTextColor(timeMenuError ? TFT_ORANGE : kUiMuted, kUiBg);
            gSubPageGfx.drawCentreString(timeMenuError ? timeMenuError : time_sync::status(), center, 138, 1);
            drawPageFooter("TURN=select  PRESS=change  USER=back", cursor == kTimeBackRow);
        }
    } else if (view == View::Mqtt) {
        mqtt_settings_ui::draw();
    } else if (view == View::Address) {
        drawPageHeader("Channel / RF Address");
        for (uint8_t i = 0; i < kJumperCount; ++i) {
            char label[28];
            snprintf(label, sizeof(label), "Jumper %u   %s", static_cast<unsigned>(i + 1),
                     (openJumpers & (1U << i)) ? "Open (0)" : "Connected (1)");
            drawRow(label, i, 30 + 24 * i, 20);
        }
        drawPageFooter("TURN=select  PRESS=toggle  USER=back", cursor == kJumperCount);
    } else {
        drawPageHeader("Max Duty Cycle");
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

void resumeSettings()
{
    encSnapshot = g.encRaw;
    dirty = true;
}

void deinit()
{
    temperature_log::stopExport();
    ntpServerEditor.finish();
    if (view == View::Wifi) {
        page_wifi::deinit();
    }
    target = activeTarget;
    saveSettings();
    txNotice = {};
    mqtt_settings_ui::deinit();
}
}  // namespace page_thermostat
