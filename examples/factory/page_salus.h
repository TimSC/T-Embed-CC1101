#pragma once

namespace page_salus {
namespace {
constexpr uint8_t kJumperCount = 5;
constexpr const char* kActions[] = {"Send ON", "Send OFF", "Select address", "Enable radio TX"};
constexpr uint8_t kAddressAction = 2;
constexpr uint8_t kRadioTxAction = 3;
constexpr uint8_t kMainBack = sizeof(kActions) / sizeof(kActions[0]);

uint8_t openJumpers = 0;
uint8_t focus = 0;
bool selectingAddress = false;
bool screenDirty = true;
int32_t encSnapshot = 0;
char lastAction[28] = "No test run yet";

void formatJumpers(const uint8_t mask, char (&pattern)[kJumperCount + 1])
{
    for (uint8_t i = 0; i < kJumperCount; ++i) {
        pattern[i] = (mask & (1U << i)) ? '0' : '1';
    }
    pattern[kJumperCount] = '\0';
}

void drawRow(const char* label, const uint8_t row, const int16_t x,
             const int16_t y, const int16_t width, const int16_t height)
{
    const bool selected = focus == row;
    const uint16_t bg = selected ? TFT_CYAN : kUiCard;
    gSubPageGfx.fillRoundRect(x, y, width, height, 5, bg);
    gSubPageGfx.drawRoundRect(x, y, width, height, 5, selected ? TFT_CYAN : kUiEdge);
    gSubPageGfx.setTextColor(selected ? TFT_BLACK : TFT_WHITE, bg);
    gSubPageGfx.drawString(label, x + 8, y + (height - 8) / 2, 1);
}
}  // namespace

void init()
{
    focus = 0;
    selectingAddress = false;
    screenDirty = true;
    encSnapshot = g.encRaw;
    snprintf(lastAction, sizeof(lastAction), "No test run yet");
}

void update()
{
    const uint8_t back = selectingAddress ? kJumperCount : kMainBack;
    const int32_t delta = takeEncoderDelta(encSnapshot);
    if (delta != 0) {
        const int32_t itemCount = back + 1;
        focus = (focus + delta % itemCount + itemCount) % itemCount;
        screenDirty = true;
    }

    const bool userBack = takeUserButton();
    const bool activate = takeEncoderButton();
    if (!userBack && !activate) {
        return;
    }

    if (userBack || focus == back) {
        if (selectingAddress) {
            selectingAddress = false;
            focus = kAddressAction;
        } else {
            requestExitSubPage();
        }
    } else if (selectingAddress) {
        openJumpers ^= 1U << focus;
    } else if (focus == kAddressAction) {
        selectingAddress = true;
        focus = 0;
    } else if (focus == kRadioTxAction) {
        snprintf(lastAction, sizeof(lastAction), "Radio TX unavailable");
    } else {
        char pattern[kJumperCount + 1];
        formatJumpers(openJumpers, pattern);
        const char* heat = focus == 0 ? "ON" : "OFF";
        snprintf(lastAction, sizeof(lastAction), "%s at %s", heat, pattern);
        Serial.printf("[Salus dry run] Heat %s, jumpers=%s. No RF sent.\n", heat, pattern);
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
    drawPageHeader(selectingAddress ? "Salus Address" : "Salus Dry Run", TFT_CYAN);

    char pattern[kJumperCount + 1];
    formatJumpers(openJumpers, pattern);
    if (selectingAddress) {
        for (uint8_t i = 0; i < kJumperCount; ++i) {
            char row[28];
            snprintf(row, sizeof(row), "Jumper %u   %s", static_cast<unsigned>(i + 1),
                     pattern[i] == '1' ? "Connected (1)" : "Open (0)");
            drawRow(row, i, 8, 29 + 24 * i, gSubPageGfx.width() - 16, 21);
        }
        drawPageFooter("TURN=select  PRESS=toggle  USER=back", focus == kJumperCount);
    } else {
        for (uint8_t i = 0; i < kMainBack; ++i) {
            drawRow(kActions[i], i, 8, 36 + 25 * i, 122, 21);
        }
        const int16_t panelWidth = gSubPageGfx.width() - 146;
        gSubPageGfx.fillRoundRect(138, 36, panelWidth, 96, 6, kUiPanel);
        gSubPageGfx.setTextColor(kUiMuted, kUiPanel);
        gSubPageGfx.drawString("JUMPERS 1-5", 146, 46, 1);
        gSubPageGfx.setTextColor(TFT_WHITE, kUiPanel);
        gSubPageGfx.drawString(pattern, 146, 61, 4);
        gSubPageGfx.drawString(lastAction, 146, 95, 1);
        gSubPageGfx.setTextColor(TFT_CYAN, kUiPanel);
        gSubPageGfx.drawString("Simulation only", 146, 113, 1);
        drawPageFooter("TURN=select  PRESS=test  USER=back", focus == kMainBack);
    }

    board_spi_deselect_all();
    gSubPageGfx.endFrame();
    screenDirty = false;
}

void deinit() {}
}  // namespace page_salus
