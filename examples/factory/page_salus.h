#pragma once

namespace page_salus {
constexpr uint8_t kThermostatOpenJumpers = 0U;  // 11111: all jumpers connected.

namespace {
constexpr uint8_t kJumperCount = 5;
constexpr const char* kActions[] = {"Send ON", "Send OFF", "Select address", "Enable radio TX", "TX settings"};
constexpr uint8_t kAddressAction = 2;
constexpr uint8_t kRadioTxAction = 3;
constexpr uint8_t kTxSettingsAction = 4;
constexpr uint8_t kMainBack = sizeof(kActions) / sizeof(kActions[0]);

// Frame layout documented in SalusRT300RF.md: a 24-bit 0xAAAAAA preamble, then
// the payload MSB first as 2D D4 <addr> <heat> <addr|heat> 5A.
constexpr uint8_t kSalusIdByte0 = 0x2D;
constexpr uint8_t kSalusIdByte1 = 0xD4;
constexpr uint8_t kSalusTailByte = 0x5A;
constexpr uint8_t kSalusHeatOn = 0x01;
constexpr uint8_t kSalusHeatOff = 0x02;
constexpr uint8_t kSalusPayloadBytes = 6;
constexpr uint8_t kSalusPreambleBits = 24;

// TX modulation settings, tunable from the device (SalusRT300RF.md defaults).
constexpr float kSalusTxFreqMHz = 868.286f;
constexpr uint16_t kSalusTxBaudChoices[] = {600, 1200, 1600, 2400, 3200, 4800};
constexpr uint8_t kSalusTxBaudCount = sizeof(kSalusTxBaudChoices) / sizeof(kSalusTxBaudChoices[0]);
constexpr uint8_t kSalusTxBaudDefault = 3;  // 2400
constexpr float kSalusTxDevDefaultKHz = 20.0f;  // 20 kHz verified working against the boiler
constexpr float kSalusTxDevMinKHz = 2.0f;
constexpr float kSalusTxDevMaxKHz = 80.0f;
constexpr uint8_t kTxParamCount = 2;

uint8_t openJumpers = 0;
bool heatOn = true;
bool radioTxEnabled = false;
bool txSettings = false;
uint8_t txFocus = 0;
float txDevKHz = kSalusTxDevDefaultKHz;
uint8_t txBaudIndex = kSalusTxBaudDefault;
uint8_t focus = 0;
bool selectingAddress = false;
bool screenDirty = true;
int32_t encSnapshot = 0;
char lastAction[32] = "No test run yet";

void formatJumpers(const uint8_t mask, char (&pattern)[kJumperCount + 1])
{
    for (uint8_t i = 0; i < kJumperCount; ++i) {
        pattern[i] = (mask & (1U << i)) ? '0' : '1';
    }
    pattern[kJumperCount] = '\0';
}

// An open jumper sets a bit in the third payload byte: jumper 1 open gives
// 0x80 down to jumper 5 open giving 0x08 (SalusRT300RF.md jumper table).
uint8_t salusAddressByte(const uint8_t openMask)
{
    uint8_t addr = 0;
    for (uint8_t i = 0; i < kJumperCount; ++i) {
        if (openMask & (1U << i)) {
            addr |= 1U << (kJumperCount + 2 - i);
        }
    }
    return addr;
}

void buildSalusPayload(const uint8_t openMask, const bool on,
                       uint8_t (&payload)[kSalusPayloadBytes])
{
    const uint8_t addr = salusAddressByte(openMask);
    const uint8_t heat = on ? kSalusHeatOn : kSalusHeatOff;
    payload[0] = kSalusIdByte0;
    payload[1] = kSalusIdByte1;
    payload[2] = addr;
    payload[3] = heat;
    payload[4] = addr | heat;
    payload[5] = kSalusTailByte;
}

page_cc1101::TxResult sendHeatPayload(const uint8_t (&payload)[kSalusPayloadBytes], const float baudKbps,
                                     const float devKHz, const bool cancelHeat = false)
{
    uint8_t airBytes[kSalusPayloadBytes + 1] = {0xAA};
    memcpy(airBytes + 1, payload, sizeof(payload));
    return page_cc1101::sendSalusFrame(airBytes, sizeof(airBytes), kSalusTxFreqMHz, baudKbps, devKHz, cancelHeat);
}

void formatPayloadHex(const uint8_t (&payload)[kSalusPayloadBytes],
                      char (&out)[3 * kSalusPayloadBytes + 1])
{
    snprintf(out, 3, "%02X", payload[0]);
    for (uint8_t i = 1; i < kSalusPayloadBytes; ++i) {
        // The separator overwrites the previous byte's NUL terminator.
        snprintf(out + 3 * i - 1, 4, " %02X", payload[i]);
    }
    out[3 * kSalusPayloadBytes] = '\0';
}

// The 0xAAAAAA preamble followed by the payload, MSB first, as on the wire.
void formatSalusFrameBits(const uint8_t (&payload)[kSalusPayloadBytes],
                          char (&out)[kSalusPreambleBits + 8 * kSalusPayloadBytes + 1])
{
    uint8_t pos = 0;
    for (uint8_t i = 0; i < kSalusPreambleBits; ++i) {
        out[pos++] = (i % 2 == 0) ? '1' : '0';
    }
    for (uint8_t byte = 0; byte < kSalusPayloadBytes; ++byte) {
        for (int8_t bit = 7; bit >= 0; --bit) {
            out[pos++] = (payload[byte] >> bit) & 1 ? '1' : '0';
        }
    }
    out[pos] = '\0';
}

void drawRow(const char* label, const bool selected, const int16_t x,
             const int16_t y, const int16_t width, const int16_t height)
{
    const uint16_t bg = selected ? TFT_CYAN : kUiCard;
    gSubPageGfx.fillRoundRect(x, y, width, height, 5, bg);
    gSubPageGfx.drawRoundRect(x, y, width, height, 5, selected ? TFT_CYAN : kUiEdge);
    gSubPageGfx.setTextColor(selected ? TFT_BLACK : TFT_WHITE, bg);
    gSubPageGfx.drawString(label, x + 8, y + (height - 8) / 2, 1);
}
}  // namespace

page_cc1101::TxResult sendThermostatHeatRequest(const bool on, const uint8_t openMask,
                                               const bool cancelHeat)
{
    uint8_t payload[kSalusPayloadBytes];
    buildSalusPayload(openMask, on, payload);
    return sendHeatPayload(payload, kSalusTxBaudChoices[kSalusTxBaudDefault] / 1000.0f,
                           kSalusTxDevDefaultKHz, cancelHeat);
}

void init()
{
    focus = 0;
    selectingAddress = false;
    txSettings = false;
    txFocus = 0;
    screenDirty = true;
    encSnapshot = g.encRaw;
    heatOn = true;
    radioTxEnabled = false;
    snprintf(lastAction, sizeof(lastAction), "No test run yet");
}

void update()
{
    const int32_t delta = takeEncoderDelta(encSnapshot);
    if (delta != 0) {
        if (txSettings) {
            if (txFocus == 0) {
                const float next = txDevKHz + static_cast<float>(delta);
                txDevKHz = next < kSalusTxDevMinKHz ? kSalusTxDevMinKHz
                          : (next > kSalusTxDevMaxKHz ? kSalusTxDevMaxKHz : next);
            } else {
                const int32_t index =
                    static_cast<int32_t>(txBaudIndex) + delta % kSalusTxBaudCount;
                txBaudIndex = static_cast<uint8_t>((index % kSalusTxBaudCount) + kSalusTxBaudCount) % kSalusTxBaudCount;
            }
            screenDirty = true;
        } else {
            const uint8_t back = selectingAddress ? kJumperCount : kMainBack;
            const int32_t itemCount = back + 1;
            focus = (focus + delta % itemCount + itemCount) % itemCount;
            screenDirty = true;
        }
    }

    const bool userBack = takeUserButton();
    const bool activate = takeEncoderButton();
    if (txSettings) {
        if (userBack) {
            txSettings = false;
            focus = kTxSettingsAction;
        } else if (activate) {
            txFocus = 1 - txFocus;
        }
        screenDirty = true;
        return;
    }
    if (!userBack && !activate) {
        return;
    }

    if (userBack || focus == kMainBack) {
        if (selectingAddress) {
            selectingAddress = false;
            focus = kAddressAction;
        } else {
            requestExitSubPage();
        }
    } else if (selectingAddress) {
        openJumpers ^= 1U << focus;
        radioTxEnabled = false;
    } else if (focus == kAddressAction) {
        selectingAddress = true;
        focus = 0;
    } else if (focus == kRadioTxAction) {
        radioTxEnabled = !radioTxEnabled;
        snprintf(lastAction, sizeof(lastAction), radioTxEnabled ? "Radio TX enabled" : "Radio TX disabled");
        Serial.printf("[Salus] %s\n", lastAction);
    } else if (focus == kTxSettingsAction) {
        txSettings = true;
        txFocus = 0;
    } else {
        heatOn = focus == 0;
        char pattern[kJumperCount + 1];
        formatJumpers(openJumpers, pattern);
        const char* heat = heatOn ? "ON" : "OFF";
        uint8_t payload[kSalusPayloadBytes];
        buildSalusPayload(openJumpers, heatOn, payload);
        char payloadHex[3 * kSalusPayloadBytes + 1];
        formatPayloadHex(payload, payloadHex);
        char frameBits[kSalusPreambleBits + 8 * kSalusPayloadBytes + 1];
        formatSalusFrameBits(payload, frameBits);
        if (radioTxEnabled) {
            const float baudKbps = static_cast<float>(kSalusTxBaudChoices[txBaudIndex]) / 1000.0f;
            const auto result = sendHeatPayload(payload, baudKbps, txDevKHz);
            const char* status = result == page_cc1101::TxResult::Sent ? "RF sent." :
                result == page_cc1101::TxResult::BudgetFull ? "Airtime budget full." : "RF send failed.";
            snprintf(lastAction, sizeof(lastAction), "%s %s%s", heat, payloadHex,
                     result == page_cc1101::TxResult::Sent ? "" :
                     result == page_cc1101::TxResult::BudgetFull ? " TX-HELD" : " TX-FAIL");
            Serial.printf("[Salus] Heat %s, jumpers=%s. Payload %s, frame bits %s. %.3f MHz %g kbps %g kHz dev. %s\n",
                          heat, pattern, payloadHex, frameBits, kSalusTxFreqMHz, baudKbps,
                          txDevKHz, status);
        } else {
            snprintf(lastAction, sizeof(lastAction), "%s %s", heat, payloadHex);
            Serial.printf("[Salus dry run] Heat %s, jumpers=%s. Payload %s. Frame bits %s. No RF sent.\n",
                          heat, pattern, payloadHex, frameBits);
        }
    }
    screenDirty = true;
}

void render()
{
    if (!screenDirty) {
        return;
    }

    board_prepare_display();
    gSubPageGfx.beginFrame();
    gSubPageGfx.fillScreen(kUiBg);
    drawPageHeader(txSettings ? "Salus TX settings" : (selectingAddress ? "Salus Address" : "Salus Dry Run"),
                   TFT_CYAN);

    char pattern[kJumperCount + 1];
    formatJumpers(openJumpers, pattern);
    if (txSettings) {
        char row[28];
        snprintf(row, sizeof(row), "Deviation  %d kHz", static_cast<int>(txDevKHz));
        drawRow(row, txFocus == 0, 8, 60, gSubPageGfx.width() - 16, 21);
        snprintf(row, sizeof(row), "Baud rate  %u",
                 static_cast<unsigned>(kSalusTxBaudChoices[txBaudIndex]));
        drawRow(row, txFocus == 1, 8, 90, gSubPageGfx.width() - 16, 21);
        drawPageFooter("TURN=adjust  PRESS=switch row  USER=back", false);
    } else if (selectingAddress) {
        for (uint8_t i = 0; i < kJumperCount; ++i) {
            char row[28];
            snprintf(row, sizeof(row), "Jumper %u   %s", static_cast<unsigned>(i + 1),
                     pattern[i] == '1' ? "Connected (1)" : "Open (0)");
            drawRow(row, focus == i, 8, 29 + 24 * i, gSubPageGfx.width() - 16, 21);
        }
        drawPageFooter("TURN=select  PRESS=toggle  USER=back", focus == kJumperCount);
    } else {
        for (uint8_t i = 0; i < kMainBack; ++i) {
            drawRow(kActions[i], focus == i, 8, 36 + 25 * i, 122, 21);
        }
        const int16_t panelWidth = gSubPageGfx.width() - 146;
        gSubPageGfx.fillRoundRect(138, 36, panelWidth, 96, 6, kUiPanel);
        gSubPageGfx.setTextColor(kUiMuted, kUiPanel);
        gSubPageGfx.drawString("JUMPERS 1-5", 146, 46, 1);
        gSubPageGfx.setTextColor(TFT_WHITE, kUiPanel);
        gSubPageGfx.drawString(pattern, 146, 61, 4);
        uint8_t payload[kSalusPayloadBytes];
        buildSalusPayload(openJumpers, heatOn, payload);
        char payloadHex[3 * kSalusPayloadBytes + 1];
        formatPayloadHex(payload, payloadHex);
        gSubPageGfx.drawString(lastAction, 146, 95, 1);
        gSubPageGfx.drawString(payloadHex, 146, 107, 1);
        gSubPageGfx.setTextColor(TFT_CYAN, kUiPanel);
        gSubPageGfx.drawString(radioTxEnabled ? "Radio TX enabled" : "Simulation only", 146, 120, 1);
        drawPageFooter("TURN=select  PRESS=test  USER=back", focus == kMainBack);
    }

    board_spi_deselect_all();
    gSubPageGfx.endFrame();
    screenDirty = false;
}

void deinit() {}
}  // namespace page_salus
