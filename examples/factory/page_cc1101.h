#pragma once

#include "tx_airtime.h"

namespace page_cc1101 {

enum class TxResult : uint8_t { Sent, Failed, BudgetFull, RadioUnavailable };

namespace {
struct FreqChoice {
    float mhz;
    const char* label;
};

enum class RadioMode : uint8_t {
    Receive = 0,
    BurstTransmit,
    SniffOok,
    SniffFsk,
};

enum class FskCapture : uint8_t {
    Edges,
    Diagnostic,
    Clocked,
};

enum class LedEffect : uint8_t {
    None = 0,
    RxFlash,
    TxFlash,
    SniffFlash,
};

struct PulseEvent {
    uint32_t durationUs;
    bool wasHigh;
    bool carrierHigh;
};

constexpr FreqChoice kFreqChoices[] = {
    {315.0f, "315 MHz"},
    {433.92f, "433.92 MHz"},
    {868.0f, "868 MHz"},
};
constexpr uint8_t kFreqChoiceCount = sizeof(kFreqChoices) / sizeof(kFreqChoices[0]);

constexpr uint16_t kDefaultFskBaud = 1200;
constexpr uint16_t kFskBaudChoices[] = {600, kDefaultFskBaud, 1600, 2400, 3200, 4800};
constexpr float kBitRateKbps = kDefaultFskBaud / 1000.0f;
constexpr float kRxBandwidthKHz = 58.0f;
constexpr float kFskBandwidthChoicesKHz[] = {
    kRxBandwidthKHz, 67.7f, 81.3f, 101.6f, 116.1f, 135.4f, 162.5f, 203.1f,
};
constexpr float kFrequencyDeviationKHz = 5.2f;
constexpr float kMinFskDeviationKHz = 1.587f;
constexpr float kMaxFskDeviationKHz = 380.8f;
constexpr int8_t kOutputPowerDbm = 10;
constexpr bool kUseOok = true;
constexpr uint8_t kSyncWordHigh = 0x01;
constexpr uint8_t kSyncWordLow = 0x23;
constexpr uint32_t kBurstIntervalMs = 1000;
constexpr char kDefaultTxPrefix[] = "T-Embed CC1101";

constexpr int16_t kHeaderHeight = 24;
constexpr int16_t kFooterHeight = 18;
constexpr int16_t kMarginLeft = 8;
constexpr int16_t kRowFreq = 30;
constexpr int16_t kRowMode = 64;
constexpr int16_t kRowDivider = 86;
constexpr int16_t kRowInfo1 = 92;
constexpr int16_t kRowInfo2 = 108;
constexpr int16_t kRowInfo3 = 124;
constexpr int16_t kRowInfo4 = 140;

constexpr uint8_t kCcRegIocfg2 = 0x00;
constexpr uint8_t kCcRegIocfg0 = 0x02;
constexpr uint8_t kCcRegPktCtrl0 = 0x08;
constexpr uint8_t kCcRegMdmCfg2 = 0x12;
constexpr uint8_t kCcCmdSidle = 0x36;
constexpr uint8_t kCcCmdSfrx = 0x3A;
constexpr uint8_t kCcCmdSrx = 0x34;
constexpr uint8_t kCcGdoCarrierSense = 0x0E;
constexpr uint8_t kCcGdoSerialClock = 0x0B;
constexpr uint8_t kCcGdoSerialDataSync = 0x0C;
constexpr uint8_t kCcPktCtrl0SyncSerial = 0x10;
constexpr uint8_t kCcGdoSerialDataAsync = 0x0D;
constexpr uint8_t kCcPktCtrl0AsyncSerial = 0x30;
constexpr float kSniffRxBwKHz = 270.0f;
constexpr float kSniffBitRateKbps = 50.0f;

constexpr uint8_t kLedBrightness = 10;
constexpr uint32_t kLedFlashMs = 200;

constexpr size_t kPulseRingSize = 256;
constexpr uint32_t kBurstSilenceUs = 5000;
constexpr uint32_t kFskBurstGapUs = 16000;
constexpr uint8_t k868MHzRfPath = 2;
constexpr FreqChoice kFskFreqChoices[] = {
    {868.200f, "868.200 MHz"},
    {868.230f, "868.230 MHz"},
    {868.260f, "868.260 MHz"},
    {868.286f, "868.286 MHz"},
    {868.310f, "868.310 MHz"},
    {868.340f, "868.340 MHz"},
    {868.370f, "868.370 MHz"},
};
constexpr uint8_t kFskFreqChoiceCount = sizeof(kFskFreqChoices) / sizeof(kFskFreqChoices[0]);
constexpr uint8_t kDefaultFskFreqIndex = 3;
constexpr size_t kFskTimingCapacity = 256;
constexpr uint16_t kDiagnosticCapacity = 4096;
constexpr uint16_t kDiagnosticHistoryEdges = 128;
constexpr uint32_t kDiagnosticWindowUs = 400000;
constexpr uint32_t kClockedCarrierPollUs = 1000;
constexpr uint32_t kMinValidPulseUs = 80;
constexpr uint32_t kMaxValidPulseUs = 20000;
constexpr uint32_t kSniffScreenIntervalMs = 250;
constexpr uint32_t kFrameMs = 80;

SPIClass radioSpi(HSPI);
CC1101 radio = new Module(BOARD_LORA_CS, BOARD_LORA_IO0, RADIOLIB_NC, BOARD_LORA_IO2, radioSpi);
Adafruit_NeoPixel strip(WS2812_NUM_LEDS, WS2812_DATA_PIN, NEO_GRB + NEO_KHZ800);

volatile bool packetReceived = false;
volatile PulseEvent pulseRing[kPulseRingSize];
volatile uint16_t pulseHead = 0;
volatile uint16_t pulseTail = 0;
volatile uint32_t lastEdgeUs = 0;
volatile uint32_t isrEdgeCount = 0;
volatile uint32_t droppedEdges = 0;
volatile bool captureFsk = false;
volatile FskCapture fskCapture = FskCapture::Edges;
uint32_t clockedCarrierPollUs = 0;
int32_t fskTimings[kFskTimingCapacity];
bool fskBurstTruncated = false;
volatile PulseEvent diagnosticEdges[kDiagnosticCapacity];
volatile uint16_t diagnosticWrite = 0;
volatile uint16_t diagnosticCount = 0;
volatile uint16_t diagnosticHistory = 0;
volatile uint16_t diagnosticStart = 0;
volatile uint32_t diagnosticTriggerUs = 0;
volatile bool diagnosticTriggered = false;

RadioMode currentMode = RadioMode::Receive;
uint8_t currentFreqIndex = 1;
uint8_t fskFreqIndex = kDefaultFskFreqIndex;
float fskBandwidthKHz = kRxBandwidthKHz;
float fskDeviationKHz = kFrequencyDeviationKHz;
uint16_t fskBaud = kDefaultFskBaud;
unsigned long lastBurstAtMs = 0;
uint32_t burstCounter = 0;
uint32_t rxCounter = 0;
String burstPrefix = kDefaultTxPrefix;
String serialCommandLine;
bool discardSerialCommand = false;
constexpr size_t kSerialCommandLimit = 256;


String lastRxPayload;
float lastRxRssi = 0.0f;
uint8_t lastRxLqi = 0;
bool hasLastRx = false;
bool radioReady = false;
bool screenDirty = true;
bool needFullRedraw = true;
bool needSniffStatsRedraw = false;
bool backFocused = false;
int32_t encSnapshot = 0;
uint32_t lastDrawMs = 0;

LedEffect ledEffect = LedEffect::None;
uint32_t ledEffectUntilMs = 0;
bool ledDirty = true;

uint32_t totalEdges = 0;
uint32_t burstCount = 0;
uint16_t currentBurstPulses = 0;
uint32_t currentBurstMinUs = 0;
uint32_t currentBurstMaxUs = 0;
uint16_t lastBurstPulses = 0;
uint32_t lastBurstMinUs = 0;
uint32_t lastBurstMaxUs = 0;
uint32_t lastBurstShortUs = 0;
uint32_t lastBurstLongUs = 0;
uint32_t lastEdgeAtMs = 0;
uint32_t lastSniffDrawMs = 0;
bool inBurst = false;

bool isSniffMode()
{
    return currentMode == RadioMode::SniffOok || currentMode == RadioMode::SniffFsk;
}

inline float currentFrequencyMHz()
{
    return currentMode == RadioMode::SniffFsk ? kFskFreqChoices[fskFreqIndex].mhz : kFreqChoices[currentFreqIndex].mhz;
}

inline const char* currentFrequencyLabel()
{
    return currentMode == RadioMode::SniffFsk ? kFskFreqChoices[fskFreqIndex].label : kFreqChoices[currentFreqIndex].label;
}

const char* modeLabel(const RadioMode mode)
{
    switch (mode) {
        case RadioMode::Receive:
            return "RX";
        case RadioMode::BurstTransmit:
            return "TX-BURST";
        case RadioMode::SniffOok:
            return "SNIFF-OOK";
        case RadioMode::SniffFsk:
            return "SNIFF-FSK";
        default:
            return "?";
    }
}

#if defined(ESP32)
void IRAM_ATTR onPacketReceived()
{
    packetReceived = true;
}

void IRAM_ATTR triggerFskDiagnostic(const uint32_t now)
{
    diagnosticStart = (diagnosticWrite + kDiagnosticCapacity - diagnosticHistory) % kDiagnosticCapacity;
    diagnosticCount = diagnosticHistory;
    diagnosticTriggerUs = now;
    diagnosticTriggered = true;
}

void IRAM_ATTR bufferFskSample(const uint32_t now, const bool high, const bool carrierHigh)
{
    if (diagnosticCount == kDiagnosticCapacity ||
        (diagnosticTriggered && now - diagnosticTriggerUs >= kDiagnosticWindowUs)) {
        return;
    }

    volatile PulseEvent& edge = diagnosticEdges[diagnosticWrite];
    edge.durationUs = now - lastEdgeUs;
    edge.wasHigh = high;
    edge.carrierHigh = carrierHigh;
    lastEdgeUs = now;
    diagnosticWrite = (diagnosticWrite + 1U) % kDiagnosticCapacity;
    if (diagnosticTriggered) {
        diagnosticCount++;
    } else if (diagnosticHistory < kDiagnosticHistoryEdges) {
        diagnosticHistory++;
    }
}

void IRAM_ATTR onFskClock()
{
    // GDO2 data is set up by the CC1101 on the falling edge of GDO0.
    bufferFskSample(micros(), digitalRead(BOARD_LORA_IO2), false);
}

void IRAM_ATTR onSniffEdge()
{
    const uint32_t now = micros();
    const bool carrierHigh = captureFsk && digitalRead(BOARD_LORA_IO0);
    if (fskCapture == FskCapture::Diagnostic) {
        if (!diagnosticTriggered && carrierHigh) {
            triggerFskDiagnostic(now);
        }
        bufferFskSample(now, !digitalRead(BOARD_LORA_IO2), carrierHigh);
        return;
    }
    if (captureFsk && !carrierHigh) {
        return;
    }
    const uint32_t dur = now - lastEdgeUs;
    lastEdgeUs = now;

    const uint16_t next = (pulseHead + 1U) % kPulseRingSize;
    if (next != pulseTail) {
        pulseRing[pulseHead].durationUs = dur;
        pulseRing[pulseHead].wasHigh = captureFsk && !digitalRead(BOARD_LORA_IO2);
        pulseHead = next;
    } else {
        droppedEdges++;
    }
    isrEdgeCount++;
}
#else
void onPacketReceived() { packetReceived = true; }
void onSniffEdge() {}
void onFskClock() {}
void triggerFskDiagnostic(uint32_t) {}
#endif

void triggerLedEffect(const LedEffect effect)
{
    ledEffect = effect;
    ledEffectUntilMs = millis() + kLedFlashMs;
    ledDirty = true;
}

void setStripColor(const uint8_t r, const uint8_t g, const uint8_t b)
{
    for (int i = 0; i < WS2812_NUM_LEDS; ++i) {
        strip.setPixelColor(i, strip.Color(r, g, b));
    }
    strip.show();
}

void updateLeds()
{
    if (!ledDirty) {
        return;
    }

    ledDirty = false;
    if (ledEffect == LedEffect::None || millis() > ledEffectUntilMs) {
        ledEffect = LedEffect::None;
        setStripColor(0, 0, 0);
        return;
    }

    switch (ledEffect) {
        case LedEffect::RxFlash:
            setStripColor(0, kLedBrightness, 0);
            break;
        case LedEffect::TxFlash:
            setStripColor(0, 0, kLedBrightness);
            break;
        case LedEffect::SniffFlash:
            setStripColor(kLedBrightness, 0, kLedBrightness);
            break;
        case LedEffect::None:
        default:
            setStripColor(0, 0, 0);
            break;
    }
}

void checkLedTimeout()
{
    if (ledEffect != LedEffect::None && millis() > ledEffectUntilMs) {
        ledDirty = true;
    }
}

void drawHeader()
{
    tft.fillRect(0, 0, tft.width(), kHeaderHeight, TFT_NAVY);
    tft.setTextColor(TFT_WHITE, TFT_NAVY);
    tft.drawString("CC1101 Send / Recv", kMarginLeft, 6, 2);
    tft.setTextDatum(TR_DATUM);
    tft.setTextColor(TFT_CYAN, TFT_NAVY);
    tft.drawString("Factory", tft.width() - kMargin, 7, 1);
    tft.setTextDatum(TL_DATUM);
}

void drawFooter(const char* msg)
{
    const int16_t y = tft.height() - kFooterHeight;
    tft.fillRect(0, y, tft.width(), kFooterHeight, TFT_DARKGREY);
    tft.setTextColor(TFT_WHITE, TFT_DARKGREY);
    tft.drawString(msg, kMarginLeft, y + 3, 1);
    drawBackButton(backFocused);
}

void drawFreqRow()
{
    tft.fillRect(0, kRowFreq, tft.width(), 28, TFT_BLACK);
    tft.setTextColor(TFT_CYAN, TFT_BLACK);
    tft.drawString("FREQ:", kMarginLeft, kRowFreq + 8, 1);

    uint16_t color = TFT_ORANGE;
    if (currentFreqIndex == 0) {
        color = TFT_GREEN;
    } else if (currentFreqIndex == 1) {
        color = TFT_YELLOW;
    }

    tft.setTextColor(color, TFT_BLACK);
    tft.drawString(currentFrequencyLabel(), kMarginLeft + 50, kRowFreq, 4);
}

void drawModeRow()
{
    tft.fillRect(0, kRowMode, tft.width(), 18, TFT_BLACK);
    tft.setTextColor(TFT_CYAN, TFT_BLACK);
    tft.drawString("MODE:", kMarginLeft, kRowMode + 2, 1);

    uint16_t color = TFT_WHITE;
    const char* label = "?";
    switch (currentMode) {
        case RadioMode::Receive:
            color = TFT_GREEN;
            label = "RX";
            break;
        case RadioMode::BurstTransmit:
            color = TFT_ORANGE;
            label = "TX BURST";
            break;
        case RadioMode::SniffOok:
            color = TFT_MAGENTA;
            label = "SNIFF OOK";
            break;
        case RadioMode::SniffFsk:
            color = TFT_RED;
            label = "REC FSK";
            break;
        default:
            break;
    }

    tft.setTextColor(color, TFT_BLACK);
    tft.drawString(label, kMarginLeft + 50, kRowMode, 2);
}

void drawDivider()
{
    tft.drawFastHLine(0, kRowDivider, tft.width(), TFT_DARKGREY);
}

void drawReceiveRows()
{
    tft.fillRect(0, kRowInfo1, tft.width(), tft.height() - kFooterHeight - kRowInfo1, TFT_BLACK);

    tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    tft.drawString("Last RX:", kMarginLeft, kRowInfo1, 1);

    if (!hasLastRx) {
        tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
        tft.drawString("(none)", kMarginLeft + 56, kRowInfo1, 1);
        return;
    }

    String payload = lastRxPayload;
    if (payload.length() > 38) {
        payload = payload.substring(0, 35) + "...";
    }

    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString(payload, kMarginLeft, kRowInfo2, 1);

    char line[48];
    snprintf(line, sizeof(line), "RSSI: %.0f dBm   LQI: %u", lastRxRssi, static_cast<unsigned>(lastRxLqi));
    tft.setTextColor(TFT_CYAN, TFT_BLACK);
    tft.drawString(line, kMarginLeft, kRowInfo3, 1);

    snprintf(line, sizeof(line), "RX count: %lu", static_cast<unsigned long>(rxCounter));
    tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    tft.drawString(line, kMarginLeft, kRowInfo4, 1);
}

void drawTransmitRows()
{
    tft.fillRect(0, kRowInfo1, tft.width(), tft.height() - kFooterHeight - kRowInfo1, TFT_BLACK);

    tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    tft.drawString("Burst TX:", kMarginLeft, kRowInfo1, 1);

    char line[64];
    snprintf(line, sizeof(line), "Every %lu ms", static_cast<unsigned long>(kBurstIntervalMs));
    tft.setTextColor(TFT_CYAN, TFT_BLACK);
    tft.drawString(line, kMarginLeft, kRowInfo2, 1);

    snprintf(line, sizeof(line), "TX count: %lu", static_cast<unsigned long>(burstCounter));
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString(line, kMarginLeft, kRowInfo3, 2);

    String prefix = burstPrefix;
    if (prefix.length() > 32) {
        prefix = prefix.substring(0, 29) + "...";
    }
    tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    tft.drawString(prefix, kMarginLeft, kRowInfo4, 1);
}

void drawSniffRows()
{
    tft.fillRect(0, kRowInfo1, tft.width(), tft.height() - kFooterHeight - kRowInfo1, TFT_BLACK);

    tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    tft.drawString(currentMode == RadioMode::SniffFsk ? "FSK capture (USB serial):" : "OOK sniff:", kMarginLeft, kRowInfo1, 1);

    char line[64];
    snprintf(line, sizeof(line), "Edges: %lu   Bursts: %lu",
             static_cast<unsigned long>(totalEdges),
             static_cast<unsigned long>(burstCount));
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString(line, kMarginLeft, kRowInfo2, 1);

    if (lastBurstPulses > 0) {
        snprintf(line, sizeof(line), "Last: %u pulses", static_cast<unsigned>(lastBurstPulses));
        tft.setTextColor(TFT_CYAN, TFT_BLACK);
        tft.drawString(line, kMarginLeft, kRowInfo3, 1);

        snprintf(line, sizeof(line), "S~%luus L~%luus",
                 static_cast<unsigned long>(lastBurstShortUs),
                 static_cast<unsigned long>(lastBurstLongUs));
        tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
        tft.drawString(line, kMarginLeft, kRowInfo4, 1);
    } else {
        tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
        tft.drawString(currentMode == RadioMode::SniffFsk ? "Waiting for thermostat..." : "Press the remote near antenna...", kMarginLeft, kRowInfo3, 1);
    }
}

void redrawAll()
{
    board_prepare_display();

    if (needFullRedraw) {
        needFullRedraw = false;
        tft.fillRect(0, 0, tft.width(), tft.height(), TFT_BLACK);
        drawHeader();
        tft.fillRect(0, kHeaderHeight, tft.width(), tft.height() - kHeaderHeight - kFooterHeight, TFT_BLACK);
        drawFreqRow();
        drawModeRow();
        drawDivider();

        if (isSniffMode()) {
            drawSniffRows();
        } else if (currentMode == RadioMode::Receive) {
            drawReceiveRows();
        } else {
            drawTransmitRows();
        }

        if (!radioReady) {
            drawFooter("Radio init failed");
        } else if (backFocused) {
            drawFooter("BOOT=back  USER=freq");
        } else if (currentMode == RadioMode::SniffFsk) {
            drawFooter("USER=freq  BOOT=stop");
        } else {
            drawFooter("USER=freq  BOOT=mode");
        }
        board_spi_deselect_all();
        return;
    }

    if (isSniffMode()) {
        if (needSniffStatsRedraw) {
            needSniffStatsRedraw = false;
            drawSniffRows();
        }
        board_spi_deselect_all();
        return;
    }

    if (currentMode == RadioMode::Receive) {
        drawReceiveRows();
    } else {
        drawTransmitRows();
    }
    board_spi_deselect_all();
}

void printHelp()
{
    Serial.println();
    Serial.println(F("CC1101 send/receive test commands:"));
    Serial.println(F("  help              - show this help"));
    Serial.println(F("  status            - show current settings"));
    Serial.println(F("  rx                - enter packet RX / stop capture"));
    Serial.println(F("  tx                - send a test packet every second"));
    Serial.println(F("  sniff             - raw OOK pulse sniffer"));
    Serial.println(F("  sniff-fsk         - Salus FSK timings to USB serial"));
    Serial.println(F("  sniff-fsk-diag    - repeat buffered FSK edge captures until stopped"));
    Serial.println(F("  sniff-fsk-clock   - capture FSK bits using the recovered clock"));
    Serial.println(F("  send <text>       - send one packet immediately"));
    Serial.println(F("  freq 315|433|868  - switch packet/OOK frequency"));
    Serial.println(F("  freq 868.286      - select an FSK capture frequency"));
    Serial.println(F("  freq list         - list FSK capture frequencies"));
    Serial.println(F("  bw 81.3           - select FSK receive bandwidth in kHz"));
    Serial.println(F("  bw list           - list FSK receive bandwidths"));
    Serial.println(F("  baud 2400         - select FSK receive symbol rate"));
    Serial.println(F("  baud list         - list FSK receive symbol rates"));
    Serial.println(F("  dev 10            - set expected FSK deviation in kHz"));
    Serial.println(F("  dev               - show expected FSK deviation"));
    Serial.println(F("  prefix <text>     - change periodic TX message prefix"));
    Serial.println(F("Hardware controls:"));
    Serial.println(F("  USER key          - cycle frequency"));
    Serial.println(F("  BOOT key          - cycle RX -> TX -> OOK -> FSK"));
    Serial.println(F("  Encoder rotate    - focus BACK"));
    Serial.println();
}

void printFskDeviation()
{
    Serial.print(F("[CC1101] FSK deviation: "));
    Serial.print(fskDeviationKHz, 3);
    Serial.print(F(" kHz requested"));
    if (currentMode == RadioMode::SniffFsk) {
        const int reg = radio.SPIgetRegValue(RADIOLIB_CC1101_REG_DEVIATN);
        if (reg >= 0) {
            // RadioLib's deviation getter in this version does not implement the datasheet formula.
            const unsigned exponent = (reg >> 4) & 0x07;
            const unsigned mantissa = reg & 0x07;
            const float programmedKHz = (RADIOLIB_CC1101_CRYSTAL_FREQ * 1000.0f / 131072.0f)
                * (8U + mantissa) * (1U << exponent);
            Serial.print(F(", "));
            Serial.print(programmedKHz, 3);
            Serial.print(F(" kHz programmed"));
        }
    }
    Serial.println('.');
}

void printStatus()
{
    Serial.println();
    Serial.print(F("[CC1101] Mode:        "));
    Serial.println(modeLabel(currentMode));
    Serial.print(F("[CC1101] Frequency:   "));
    Serial.print(currentFrequencyMHz(), 3);
    Serial.println(F(" MHz"));
    Serial.print(F("[CC1101] Modulation:  "));
    Serial.println(currentMode == RadioMode::SniffFsk || !kUseOok ? F("2-FSK") : F("OOK"));
    Serial.print(F("[CC1101] Bit rate:    "));
    const float activeBitRate = currentMode == RadioMode::SniffFsk ? fskBaud / 1000.0f :
        currentMode == RadioMode::SniffOok ? kSniffBitRateKbps : kBitRateKbps;
    Serial.print(activeBitRate, 1);
    Serial.println(F(" kbps"));
    Serial.print(F("[CC1101] RX BW:       "));
    const float activeBandwidth = currentMode == RadioMode::SniffFsk ? fskBandwidthKHz :
        currentMode == RadioMode::SniffOok ? kSniffRxBwKHz : kRxBandwidthKHz;
    Serial.print(activeBandwidth, 1);
    Serial.println(F(" kHz"));
    printFskDeviation();
    if (currentMode == RadioMode::SniffFsk) {
        Serial.println(fskCapture == FskCapture::Clocked
                           ? F("[CC1101] Output:      FSK_BITS over USB serial")
                           : F("[CC1101] Output:      FSK_RAW over USB serial"));
        return;
    }
    Serial.print(F("[CC1101] FSK preset:  "));
    Serial.println(kFskFreqChoices[fskFreqIndex].label);
    Serial.print(F("[CC1101] FSK RX BW:   "));
    Serial.print(fskBandwidthKHz, 1);
    Serial.println(F(" kHz"));
    Serial.print(F("[CC1101] FSK baud:    "));
    Serial.println(fskBaud);
    Serial.print(F("[CC1101] Sync word:   0x"));
    Serial.print(kSyncWordHigh, HEX);
    Serial.print(F(" 0x"));
    Serial.println(kSyncWordLow, HEX);
    Serial.print(F("[CC1101] TX prefix:   "));
    Serial.println(burstPrefix);
}

bool setRfPathForFrequencyIndex(const uint8_t index)
{
    pinMode(BOARD_LORA_SW1, OUTPUT);
    pinMode(BOARD_LORA_SW0, OUTPUT);

    switch (index) {
        case 0:
            digitalWrite(BOARD_LORA_SW1, HIGH);
            digitalWrite(BOARD_LORA_SW0, LOW);
            return true;
        case 1:
            digitalWrite(BOARD_LORA_SW1, HIGH);
            digitalWrite(BOARD_LORA_SW0, HIGH);
            return true;
        case 2:
            digitalWrite(BOARD_LORA_SW1, LOW);
            digitalWrite(BOARD_LORA_SW0, HIGH);
            return true;
        default:
            return false;
    }
}

bool applyRadioSettings()
{
    board_spi_deselect_all();

    int state = radio.begin(currentFrequencyMHz());
    if (state != RADIOLIB_ERR_NONE) {
        Serial.print(F("[CC1101] radio.begin failed, code "));
        Serial.println(state);
        return false;
    }

    state = radio.setFrequency(currentFrequencyMHz());
    if (state != RADIOLIB_ERR_NONE) {
        Serial.print(F("[CC1101] setFrequency failed, code "));
        Serial.println(state);
        return false;
    }

    state = radio.setOOK(kUseOok);
    if (state != RADIOLIB_ERR_NONE) {
        Serial.print(F("[CC1101] setOOK failed, code "));
        Serial.println(state);
        return false;
    }

    state = radio.setBitRate(kBitRateKbps);
    if (state != RADIOLIB_ERR_NONE) {
        Serial.print(F("[CC1101] setBitRate failed, code "));
        Serial.println(state);
        return false;
    }

    state = radio.setRxBandwidth(kRxBandwidthKHz);
    if (state != RADIOLIB_ERR_NONE) {
        Serial.print(F("[CC1101] setRxBandwidth failed, code "));
        Serial.println(state);
        return false;
    }

    state = radio.setFrequencyDeviation(kFrequencyDeviationKHz);
    if (state != RADIOLIB_ERR_NONE) {
        Serial.print(F("[CC1101] setFrequencyDeviation failed, code "));
        Serial.println(state);
        return false;
    }

    state = radio.setOutputPower(kOutputPowerDbm);
    if (state != RADIOLIB_ERR_NONE) {
        Serial.print(F("[CC1101] setOutputPower failed, code "));
        Serial.println(state);
        return false;
    }

    state = radio.setSyncWord(kSyncWordHigh, kSyncWordLow);
    if (state != RADIOLIB_ERR_NONE) {
        Serial.print(F("[CC1101] setSyncWord failed, code "));
        Serial.println(state);
        return false;
    }

    return true;
}

bool initRadio()
{
    if (!setRfPathForFrequencyIndex(currentFreqIndex)) {
        Serial.println(F("[CC1101] Unsupported frequency index."));
        return false;
    }

    detachInterrupt(digitalPinToInterrupt(BOARD_LORA_IO0));
    detachInterrupt(digitalPinToInterrupt(BOARD_LORA_IO2));
    packetReceived = false;

    board_spi_deselect_all();
    radioSpi.begin(BOARD_LORA_SCK, BOARD_LORA_MISO, BOARD_LORA_MOSI);
    delay(20);

    Serial.print(F("[CC1101] Initializing at "));
    Serial.print(currentFrequencyMHz(), 3);
    Serial.println(F(" MHz ..."));
    return applyRadioSettings();
}

void drainFskBuffer();
void finishFskBurst();

void resetFskDiagnostic()
{
    diagnosticWrite = 0;
    diagnosticCount = 0;
    diagnosticHistory = 0;
    diagnosticStart = 0;
    diagnosticTriggerUs = 0;
    diagnosticTriggered = false;
    clockedCarrierPollUs = 0;
}

void printFskDiagnostic()
{
    const uint16_t count = diagnosticCount;
    if (!diagnosticTriggered) {
        Serial.println(F("[CC1101] Diagnostic stopped before a carrier trigger."));
        return;
    }

    const bool full = count == kDiagnosticCapacity;
    if (fskCapture == FskCapture::Clocked) {
        uint32_t maxClockGapUs = 0;
        for (uint16_t i = 1; i < count; ++i) {
            const uint32_t gapUs = diagnosticEdges[(diagnosticStart + i) % kDiagnosticCapacity].durationUs;
            maxClockGapUs = max(maxClockGapUs, gapUs);
        }
        Serial.printf("[CC1101] Clocked capture: %u bits, %u before carrier poll, max_clock_gap_us=%lu, buffer_full=%u.\n",
                      static_cast<unsigned>(count), static_cast<unsigned>(diagnosticHistory),
                      static_cast<unsigned long>(maxClockGapUs), static_cast<unsigned>(full));
        for (uint16_t i = 0; i < count; ++i) {
            if (i % kFskTimingCapacity == 0) {
                Serial.printf("FSK_BITS offset=%u bits=", static_cast<unsigned>(i));
            }
            Serial.print(diagnosticEdges[(diagnosticStart + i) % kDiagnosticCapacity].wasHigh ? '1' : '0');
            if ((i + 1U) % kFskTimingCapacity == 0 || i + 1U == count) {
                Serial.println();
                yield();
            }
        }
        return;
    }

    Serial.printf("[CC1101] Diagnostic captured %u edges, %u before trigger, buffer_full=%u.\n",
                  static_cast<unsigned>(count), static_cast<unsigned>(diagnosticHistory),
                  static_cast<unsigned>(full));
    // Keep serial lines bounded. Rows are consecutive parts of the same capture.
    for (uint16_t offset = 0; offset < count; offset += kFskTimingCapacity) {
        const uint16_t length = min(static_cast<uint16_t>(kFskTimingCapacity),
                                    static_cast<uint16_t>(count - offset));
        Serial.printf("FSK_RAW burst=%lu truncated=%u timings_us=",
                      static_cast<unsigned long>(++burstCount),
                      static_cast<unsigned>(full && offset + length == count));
        for (uint16_t i = 0; i < length; ++i) {
            const volatile PulseEvent& edge =
                diagnosticEdges[(diagnosticStart + offset + i) % kDiagnosticCapacity];
            Serial.printf("%s%s%lu", i == 0 ? "" : ",", edge.wasHigh ? "" : "-",
                          static_cast<unsigned long>(edge.durationUs));
        }
        Serial.print(F(" carrier_at_edge="));
        for (uint16_t i = 0; i < length; ++i) {
            Serial.print(diagnosticEdges[(diagnosticStart + offset + i) % kDiagnosticCapacity].carrierHigh ? '1' : '0');
        }
        Serial.println();
        yield();
    }
}

void leaveSniffMode(const bool wasFsk)
{
    detachInterrupt(digitalPinToInterrupt(BOARD_LORA_IO0));
    detachInterrupt(digitalPinToInterrupt(BOARD_LORA_IO2));

    if (wasFsk) {
        if (fskCapture != FskCapture::Edges) {
            printFskDiagnostic();
            fskCapture = FskCapture::Edges;
        } else {
            drainFskBuffer();
            finishFskBurst();
        }
        Serial.println(F("[CC1101] FSK capture stopped."));
    }

    board_spi_deselect_all();
    (void)radio.SPIsendCommand(kCcCmdSidle);
    (void)radio.SPIsendCommand(kCcCmdSfrx);
    (void)setRfPathForFrequencyIndex(currentFreqIndex);
    (void)applyRadioSettings();
}

bool enterReceiveMode()
{
    const bool wasSniff = isSniffMode();
    const bool wasFsk = currentMode == RadioMode::SniffFsk;
    currentMode = RadioMode::Receive;
    packetReceived = false;
    needFullRedraw = true;
    screenDirty = true;

    if (wasSniff) {
        leaveSniffMode(wasFsk);
    }

    detachInterrupt(digitalPinToInterrupt(BOARD_LORA_IO0));
    detachInterrupt(digitalPinToInterrupt(BOARD_LORA_IO2));

    board_spi_deselect_all();
    radio.clearPacketSentAction();
    radio.clearPacketReceivedAction();
    (void)radio.finishTransmit();
    (void)radio.standby();

    radio.setPacketReceivedAction(onPacketReceived);
    const int state = radio.startReceive();
    if (state != RADIOLIB_ERR_NONE) {
        Serial.print(F("[CC1101] startReceive failed, code "));
        Serial.println(state);
        return false;
    }

    Serial.println(F("[CC1101] Mode switched to RX."));
    return true;
}

void enterBurstTransmitMode()
{
    const bool wasSniff = isSniffMode();
    const bool wasFsk = currentMode == RadioMode::SniffFsk;
    currentMode = RadioMode::BurstTransmit;
    lastBurstAtMs = 0;
    needFullRedraw = true;
    screenDirty = true;

    if (wasSniff) {
        leaveSniffMode(wasFsk);
    }

    detachInterrupt(digitalPinToInterrupt(BOARD_LORA_IO0));
    detachInterrupt(digitalPinToInterrupt(BOARD_LORA_IO2));

    board_spi_deselect_all();
    radio.clearPacketReceivedAction();
    radio.clearPacketSentAction();
    (void)radio.finishReceive();
    (void)radio.standby();

    Serial.println(F("[CC1101] Mode switched to TX burst."));
}

void attachSniffInterrupt()
{
    if (fskCapture == FskCapture::Clocked) {
        attachInterrupt(digitalPinToInterrupt(BOARD_LORA_IO0), onFskClock, RISING);
    } else {
        attachInterrupt(digitalPinToInterrupt(BOARD_LORA_IO2), onSniffEdge, CHANGE);
    }
}

bool enterSniffMode(const RadioMode mode = RadioMode::SniffOok,
                    const FskCapture capture = FskCapture::Edges)
{
    detachInterrupt(digitalPinToInterrupt(BOARD_LORA_IO0));
    detachInterrupt(digitalPinToInterrupt(BOARD_LORA_IO2));

    currentMode = mode;
    const bool fsk = mode == RadioMode::SniffFsk;
    captureFsk = fsk;
    fskCapture = fsk ? capture : FskCapture::Edges;
    const bool clocked = fskCapture == FskCapture::Clocked;
    needFullRedraw = true;
    screenDirty = true;

    pulseHead = 0;
    pulseTail = 0;
    droppedEdges = 0;
    fskBurstTruncated = false;
    resetFskDiagnostic();
    lastEdgeUs = micros();
    isrEdgeCount = 0;
    totalEdges = 0;
    burstCount = 0;
    currentBurstPulses = 0;
    currentBurstMinUs = 0;
    currentBurstMaxUs = 0;
    lastBurstPulses = 0;
    lastBurstMinUs = 0;
    lastBurstMaxUs = 0;
    lastBurstShortUs = 0;
    lastBurstLongUs = 0;
    lastEdgeAtMs = 0;
    lastSniffDrawMs = 0;
    inBurst = false;

    board_spi_deselect_all();
    radio.clearPacketReceivedAction();
    radio.clearPacketSentAction();
    (void)radio.finishReceive();
    (void)radio.finishTransmit();
    (void)radio.standby();

    (void)setRfPathForFrequencyIndex(fsk ? k868MHzRfPath : currentFreqIndex);
    int state = radio.setFrequency(currentFrequencyMHz());
    if (state == RADIOLIB_ERR_NONE) {
        state = radio.setOOK(!fsk);
    }
    if (state == RADIOLIB_ERR_NONE) {
        state = radio.setRxBandwidth(fsk ? fskBandwidthKHz : kSniffRxBwKHz);
    }
    if (state == RADIOLIB_ERR_NONE) {
        state = radio.setBitRate(fsk ? fskBaud / 1000.0f : kSniffBitRateKbps);
    }
    if (state == RADIOLIB_ERR_NONE && fsk) {
        state = radio.setFrequencyDeviation(fskDeviationKHz);
    }
    if (state != RADIOLIB_ERR_NONE) {
        Serial.printf("[CC1101] Sniff setup failed: %d\n", state);
        (void)enterReceiveMode();
        return false;
    }

    radio.SPIsetRegValue(kCcRegMdmCfg2, 0x00, 2, 0);
    if (clocked) {
        radio.SPIsetRegValue(kCcRegIocfg0, kCcGdoSerialClock);
        radio.SPIsetRegValue(kCcRegIocfg2, kCcGdoSerialDataSync);
        radio.SPIsetRegValue(kCcRegPktCtrl0, kCcPktCtrl0SyncSerial | 0x02);
    } else {
        radio.SPIsetRegValue(kCcRegIocfg0, fsk ? kCcGdoCarrierSense : kCcGdoSerialDataAsync);
        radio.SPIsetRegValue(kCcRegIocfg2, kCcGdoSerialDataAsync);
        radio.SPIsetRegValue(kCcRegPktCtrl0, kCcPktCtrl0AsyncSerial | 0x02);
    }

    (void)radio.SPIsendCommand(kCcCmdSidle);
    (void)radio.SPIsendCommand(kCcCmdSfrx);
    (void)radio.SPIsendCommand(kCcCmdSrx);

    pinMode(BOARD_LORA_IO0, INPUT);
    pinMode(BOARD_LORA_IO2, INPUT);
    Serial.print(fsk ? F("[CC1101] FSK capture started @ ") : F("[CC1101] Mode switched to OOK sniff @ "));
    Serial.print(currentFrequencyMHz(), 3);
    Serial.println(F(" MHz."));
    if (fsk) {
        Serial.print(F("[CC1101] FSK RX bandwidth: "));
        Serial.print(fskBandwidthKHz, 1);
        Serial.println(F(" kHz."));
        Serial.print(F("[CC1101] FSK baud: "));
        Serial.println(fskBaud);
        printFskDeviation();
    }
    if (clocked) {
        Serial.println(F("[CC1101] Clocked capture armed. Waiting for carrier."));
    } else if (fskCapture == FskCapture::Diagnostic) {
        Serial.println(F("[CC1101] Diagnostic armed. Records, prints, and re-arms until stopped."));
    }
    lastEdgeUs = micros() - (fsk && fskCapture == FskCapture::Edges ? kFskBurstGapUs : 0U);
    attachSniffInterrupt();
    return true;
}

TxAirtime txAirtime;
uint8_t maxDutyCycle = 1;
constexpr uint8_t kSalusTxRepeats = 3;

uint32_t reservePacketMs(const size_t bytes, const float baudKbps)
{
    // RadioLib waits for TX start and TX end, each with a 5 ms + 5x payload timeout.
    return 2 * (7 + static_cast<uint32_t>(ceilf(bytes * 40.0f / baudKbps)));
}

bool isBudgetBand(const float frequencyMHz)
{
    return frequencyMHz >= 868.0f && frequencyMHz <= 868.6f;
}

bool reserveAirtime(const float frequencyMHz, const uint32_t requestedMs, const bool cancelHeat = false)
{
    // Leave space for one thermostat OFF burst at the dedicated rate.
    const uint32_t offReserve = cancelHeat ? 0 : kSalusTxRepeats * reservePacketMs(7, 2.4f);
    return !isBudgetBand(frequencyMHz) || txAirtime.fits(millis(), maxDutyCycle, requestedMs + offReserve);
}

void recordTransmission(const float frequencyMHz, const uint32_t startedUs)
{
    if (isBudgetBand(frequencyMHz)) {
        const uint32_t elapsedUs = micros() - startedUs;
        txAirtime.record(millis(), (elapsedUs + 999) / 1000);
    }
}

bool sendOnePacket(String payload, const bool resumeRx)
{
    const float frequencyMHz = currentFrequencyMHz();
    if (!reserveAirtime(frequencyMHz, reservePacketMs(payload.length(), kBitRateKbps))) {
        Serial.println(F("[CC1101] TX held: airtime budget full."));
        return false;
    }
    board_spi_deselect_all();
    radio.clearPacketReceivedAction();
    radio.clearPacketSentAction();
    (void)radio.finishReceive();
    (void)radio.standby();

    Serial.print(F("[CC1101] TX -> "));
    Serial.println(payload);

    const uint32_t startedUs = micros();
    const int state = radio.transmit(payload);
    recordTransmission(frequencyMHz, startedUs);
    if (state == RADIOLIB_ERR_NONE) {
        Serial.println(F("[CC1101] TX success."));
        triggerLedEffect(LedEffect::TxFlash);
    } else if (state == RADIOLIB_ERR_PACKET_TOO_LONG) {
        Serial.println(F("[CC1101] TX failed: packet too long."));
    } else {
        Serial.print(F("[CC1101] TX failed, code "));
        Serial.println(state);
    }

    if (resumeRx) {
        return enterReceiveMode();
    }

    return state == RADIOLIB_ERR_NONE;
}

bool reinitializeRadioForCurrentMode()
{
    detachInterrupt(digitalPinToInterrupt(BOARD_LORA_IO0));
    detachInterrupt(digitalPinToInterrupt(BOARD_LORA_IO2));

    board_spi_deselect_all();
    radio.clearPacketReceivedAction();
    radio.clearPacketSentAction();
    (void)radio.finishReceive();
    (void)radio.finishTransmit();
    (void)radio.sleep();
    delay(10);

    if (!initRadio()) {
        radioReady = false;
        needFullRedraw = true;
        screenDirty = true;
        return false;
    }

    radioReady = true;
    if (currentMode == RadioMode::Receive) {
        return enterReceiveMode();
    }
    if (isSniffMode()) {
        return enterSniffMode(currentMode, fskCapture);
    }

    enterBurstTransmitMode();
    return true;
}

void handleReceivedPacket()
{
    if (!packetReceived) {
        return;
    }
    packetReceived = false;

    board_spi_deselect_all();
    String payload;
    const int state = radio.readData(payload);
    if (state == RADIOLIB_ERR_NONE) {
        rxCounter++;
        lastRxPayload = payload;
        lastRxRssi = radio.getRSSI();
        lastRxLqi = radio.getLQI();
        hasLastRx = true;
        screenDirty = true;
        triggerLedEffect(LedEffect::RxFlash);

        Serial.println(F("[CC1101] RX packet received."));
        Serial.print(F("[CC1101] Data: "));
        Serial.println(payload);
        Serial.print(F("[CC1101] RSSI: "));
        Serial.print(lastRxRssi);
        Serial.println(F(" dBm"));
        Serial.print(F("[CC1101] LQI:  "));
        Serial.println(lastRxLqi);
    } else if (state == RADIOLIB_ERR_CRC_MISMATCH) {
        Serial.println(F("[CC1101] RX CRC mismatch."));
    } else {
        Serial.print(F("[CC1101] RX readData failed, code "));
        Serial.println(state);
    }

    if (currentMode == RadioMode::Receive) {
        board_spi_deselect_all();
        const int restartState = radio.startReceive();
        if (restartState != RADIOLIB_ERR_NONE) {
            Serial.print(F("[CC1101] Failed to resume RX, code "));
            Serial.println(restartState);
        }
    }
}

void finishFskBurst()
{
    if (currentBurstPulses >= 4U) {
        burstCount++;
        lastBurstPulses = currentBurstPulses;
        lastBurstShortUs = currentBurstMinUs;
        lastBurstLongUs = currentBurstMaxUs;
        Serial.printf("FSK_RAW burst=%lu truncated=%u timings_us=",
                      static_cast<unsigned long>(burstCount),
                      static_cast<unsigned>(fskBurstTruncated));
        for (uint16_t i = 0; i < currentBurstPulses; ++i) {
            Serial.printf("%s%ld", i == 0 ? "" : ",", static_cast<long>(fskTimings[i]));
        }
        Serial.println();
        triggerLedEffect(LedEffect::SniffFlash);
        needSniffStatsRedraw = true;
        screenDirty = true;
    }
    currentBurstPulses = 0;
    fskBurstTruncated = false;
}

void drainFskBuffer()
{
    for (size_t i = 0; i < kPulseRingSize; ++i) {
        noInterrupts();
        const bool empty = pulseTail == pulseHead;
        const uint32_t lost = droppedEdges;
        const uint32_t elapsedUs = micros() - lastEdgeUs;
        if (lost != 0) {
            pulseTail = pulseHead;
            droppedEdges = 0;
        }
        if (empty || lost != 0) {
            interrupts();
            if (lost != 0) {
                fskBurstTruncated = true;
                Serial.printf("[CC1101] FSK buffer overflow: %lu dropped edges\n",
                              static_cast<unsigned long>(lost));
            }
            if (lost != 0 || elapsedUs >= kFskBurstGapUs) {
                finishFskBurst();
            }
            break;
        }

        const uint32_t duration = pulseRing[pulseTail].durationUs;
        const bool wasHigh = pulseRing[pulseTail].wasHigh;
        pulseTail = (pulseTail + 1U) % kPulseRingSize;
        interrupts();

        if (duration >= kFskBurstGapUs) {
            finishFskBurst();
        } else if (currentBurstPulses < kFskTimingCapacity) {
            const int32_t timing = static_cast<int32_t>(duration);
            fskTimings[currentBurstPulses++] = wasHigh ? timing : -timing;
            if (currentBurstPulses == 1 || duration < currentBurstMinUs) {
                currentBurstMinUs = duration;
            }
            if (currentBurstPulses == 1 || duration > currentBurstMaxUs) {
                currentBurstMaxUs = duration;
            }
        } else {
            fskBurstTruncated = true;
        }
    }

    const uint32_t now = millis();
    if (now - lastSniffDrawMs >= kSniffScreenIntervalMs) {
        totalEdges = isrEdgeCount;
        lastSniffDrawMs = now;
        needSniffStatsRedraw = true;
        screenDirty = true;
    }
}

void drainSniffBuffer()
{
    if (currentMode == RadioMode::SniffFsk) {
        if (fskCapture != FskCapture::Edges) {
            const bool clocked = fskCapture == FskCapture::Clocked;
            const uint32_t now = micros();
            if (clocked && !diagnosticTriggered && now - clockedCarrierPollUs >= kClockedCarrierPollUs) {
                clockedCarrierPollUs = now;
                board_spi_deselect_all();
                if (radio.SPIreadRegister(RADIOLIB_CC1101_REG_PKTSTATUS) & RADIOLIB_CC1101_CS) {
                    noInterrupts();
                    triggerFskDiagnostic(micros());
                    interrupts();
                }
            }
            if (diagnosticTriggered &&
                (diagnosticCount == kDiagnosticCapacity || micros() - diagnosticTriggerUs >= kDiagnosticWindowUs)) {
                detachInterrupt(digitalPinToInterrupt(clocked ? BOARD_LORA_IO0 : BOARD_LORA_IO2));
                printFskDiagnostic();
                resetFskDiagnostic();
                lastEdgeUs = micros();
                attachSniffInterrupt();
            }
        } else {
            drainFskBuffer();
        }
        return;
    }
    if (!isSniffMode()) {
        return;
    }

    noInterrupts();
    const uint32_t isrCountSnapshot = isrEdgeCount;
    interrupts();
    totalEdges = isrCountSnapshot;

    bool burstClosedThisPass = false;

    while (pulseTail != pulseHead) {
        PulseEvent ev = {};
        noInterrupts();
        ev.durationUs = pulseRing[pulseTail].durationUs;
        pulseTail = (pulseTail + 1U) % kPulseRingSize;
        interrupts();

        lastEdgeAtMs = millis();

        if (ev.durationUs >= kBurstSilenceUs) {
            if (inBurst && currentBurstPulses >= 4U) {
                lastBurstPulses = currentBurstPulses;
                lastBurstMinUs = currentBurstMinUs;
                lastBurstMaxUs = currentBurstMaxUs;
                const uint32_t mid = (lastBurstMinUs + lastBurstMaxUs) / 2U;
                lastBurstShortUs = (lastBurstMinUs + mid) / 2U;
                lastBurstLongUs = (lastBurstMaxUs + mid) / 2U;
                burstCount++;
                burstClosedThisPass = true;

                Serial.print(F("[CC1101] Burst captured: "));
                Serial.print(currentBurstPulses);
                Serial.print(F(" pulses, "));
                Serial.print(currentBurstMinUs);
                Serial.print(F("us .. "));
                Serial.print(currentBurstMaxUs);
                Serial.println(F("us"));
            }

            inBurst = false;
            currentBurstPulses = 0;
            currentBurstMinUs = 0;
            currentBurstMaxUs = 0;
            continue;
        }

        if (ev.durationUs < kMinValidPulseUs || ev.durationUs > kMaxValidPulseUs) {
            continue;
        }

        if (!inBurst) {
            inBurst = true;
            currentBurstPulses = 0;
            currentBurstMinUs = ev.durationUs;
            currentBurstMaxUs = ev.durationUs;
        }

        currentBurstPulses++;
        if (ev.durationUs < currentBurstMinUs) {
            currentBurstMinUs = ev.durationUs;
        }
        if (ev.durationUs > currentBurstMaxUs) {
            currentBurstMaxUs = ev.durationUs;
        }
    }

    if (inBurst && (millis() - lastEdgeAtMs) > 50U) {
        if (currentBurstPulses >= 4U) {
            lastBurstPulses = currentBurstPulses;
            lastBurstMinUs = currentBurstMinUs;
            lastBurstMaxUs = currentBurstMaxUs;
            const uint32_t mid = (lastBurstMinUs + lastBurstMaxUs) / 2U;
            lastBurstShortUs = (lastBurstMinUs + mid) / 2U;
            lastBurstLongUs = (lastBurstMaxUs + mid) / 2U;
            burstCount++;
            burstClosedThisPass = true;

            Serial.print(F("[CC1101] Burst captured (timeout): "));
            Serial.print(currentBurstPulses);
            Serial.println(F(" pulses"));
        }

        inBurst = false;
        currentBurstPulses = 0;
        currentBurstMinUs = 0;
        currentBurstMaxUs = 0;
    }

    const uint32_t now = millis();
    if (burstClosedThisPass) {
        lastSniffDrawMs = now;
        needSniffStatsRedraw = true;
        screenDirty = true;
        triggerLedEffect(LedEffect::SniffFlash);
    } else if ((now - lastSniffDrawMs) > kSniffScreenIntervalMs) {
        lastSniffDrawMs = now;
        needSniffStatsRedraw = true;
        screenDirty = true;
    }
}

bool parseFrequencyToIndex(const String& input, uint8_t& outIndex)
{
    String trimmed = input;
    trimmed.trim();

    if (trimmed.equals("315")) {
        outIndex = 0;
        return true;
    }
    if (trimmed.equals("433") || trimmed.equals("434")) {
        outIndex = 1;
        return true;
    }
    if (trimmed.equals("868")) {
        outIndex = 2;
        return true;
    }
    return false;
}

void printFskFrequencies()
{
    Serial.println(F("[CC1101] FSK presets (MHz):"));
    for (const auto& choice : kFskFreqChoices) {
        Serial.println(choice.mhz, 3);
    }
}

void selectFskFrequency(const uint8_t index)
{
    if (currentMode == RadioMode::SniffFsk && index != fskFreqIndex) {
        fskFreqIndex = index;
        (void)enterSniffMode(RadioMode::SniffFsk, fskCapture);
        return;
    }

    fskFreqIndex = index;
    Serial.print(F("[CC1101] FSK preset: "));
    Serial.println(kFskFreqChoices[fskFreqIndex].label);
}

void handleCommand(String line)
{
    line.trim();
    if (line.isEmpty()) {
        return;
    }

    if (line.equalsIgnoreCase("help")) {
        printHelp();
        return;
    }

    if (line.equalsIgnoreCase("status")) {
        printStatus();
        return;
    }

    if (line.equalsIgnoreCase("rx")) {
        (void)enterReceiveMode();
        return;
    }

    if (line.equalsIgnoreCase("tx")) {
        enterBurstTransmitMode();
        return;
    }

    if (line.equalsIgnoreCase("sniff")) {
        if (currentMode == RadioMode::SniffFsk) {
            leaveSniffMode(true);
        }
        (void)enterSniffMode();
        return;
    }

    if (line.equalsIgnoreCase("sniff-fsk") || line.equalsIgnoreCase("sniff-fsk-diag") ||
        line.equalsIgnoreCase("sniff-fsk-clock")) {
        const FskCapture capture = line.equalsIgnoreCase("sniff-fsk-clock") ? FskCapture::Clocked :
            line.equalsIgnoreCase("sniff-fsk-diag") ? FskCapture::Diagnostic : FskCapture::Edges;
        if (currentMode != RadioMode::SniffFsk || fskCapture != capture) {
            if (currentMode == RadioMode::SniffFsk) {
                leaveSniffMode(true);
            }
            (void)enterSniffMode(RadioMode::SniffFsk, capture);
        }
        return;
    }

    if (line.startsWith("send ")) {
        if (currentMode == RadioMode::SniffFsk) {
            Serial.println(F("[CC1101] Stop FSK capture before sending."));
            return;
        }
        String payload = line.substring(5);
        payload.trim();
        if (payload.isEmpty()) {
            Serial.println(F("[CC1101] Empty payload ignored."));
            return;
        }

        const bool resumeRx = (currentMode == RadioMode::Receive);
        (void)sendOnePacket(payload, resumeRx);
        return;
    }

    if (line.startsWith("prefix ")) {
        String prefix = line.substring(7);
        prefix.trim();
        if (prefix.isEmpty()) {
            Serial.println(F("[CC1101] Prefix cannot be empty."));
            return;
        }

        burstPrefix = prefix;
        screenDirty = true;
        needFullRedraw = true;
        Serial.print(F("[CC1101] TX prefix updated to: "));
        Serial.println(burstPrefix);
        return;
    }

    if (line.equalsIgnoreCase("dev")) {
        printFskDeviation();
        return;
    }

    if (line.startsWith("dev ")) {
        String deviation = line.substring(4);
        deviation.trim();
        const char* input = deviation.c_str();
        char* end = nullptr;
        const float requested = strtof(input, &end);
        if (end == input || *end != '\0' ||
            !(requested >= kMinFskDeviationKHz && requested <= kMaxFskDeviationKHz)) {
            Serial.println(F("[CC1101] Use dev <kHz> between 1.587 and 380.8."));
            return;
        }

        const bool changed = fskDeviationKHz != requested;
        fskDeviationKHz = requested;
        if (changed && currentMode == RadioMode::SniffFsk) {
            (void)enterSniffMode(RadioMode::SniffFsk, fskCapture);
        } else {
            printFskDeviation();
        }
        return;
    }

    if (line.startsWith("baud ")) {
        String baud = line.substring(5);
        baud.trim();
        for (const uint16_t choice : kFskBaudChoices) {
            if (baud.equals(String(choice))) {
                const bool changed = fskBaud != choice;
                fskBaud = choice;
                if (changed && currentMode == RadioMode::SniffFsk) {
                    (void)enterSniffMode(RadioMode::SniffFsk, fskCapture);
                } else {
                    Serial.print(F("[CC1101] FSK baud: "));
                    Serial.println(fskBaud);
                }
                return;
            }
        }
        if (!baud.equalsIgnoreCase("list")) {
            Serial.println(F("[CC1101] Unsupported FSK baud rate."));
        }
        Serial.println(F("[CC1101] FSK receive symbol rates (baud):"));
        for (const uint16_t choice : kFskBaudChoices) {
            Serial.println(choice);
        }
        return;
    }

    if (line.startsWith("bw ")) {
        String bandwidth = line.substring(3);
        bandwidth.trim();
        if (!bandwidth.equalsIgnoreCase("list")) {
            const char* input = bandwidth.c_str();
            char* end = nullptr;
            const float requested = strtof(input, &end);
            if (end != input && *end == '\0') {
                for (const float choice : kFskBandwidthChoicesKHz) {
                    if (fabsf(requested - choice) <= 0.051f) {
                        const bool changed = fskBandwidthKHz != choice;
                        fskBandwidthKHz = choice;
                        if (changed && currentMode == RadioMode::SniffFsk) {
                            (void)enterSniffMode(RadioMode::SniffFsk, fskCapture);
                        } else {
                            Serial.print(F("[CC1101] FSK RX bandwidth: "));
                            Serial.print(fskBandwidthKHz, 1);
                            Serial.println(F(" kHz."));
                        }
                        return;
                    }
                }
            }
            Serial.println(F("[CC1101] Unsupported FSK receive bandwidth."));
        }
        Serial.println(F("[CC1101] FSK receive bandwidths (kHz):"));
        for (const float choice : kFskBandwidthChoicesKHz) {
            Serial.println(choice, 1);
        }
        return;
    }

    if (line.startsWith("freq ")) {
        String frequency = line.substring(5);
        frequency.trim();
        if (frequency.equalsIgnoreCase("list")) {
            printFskFrequencies();
            return;
        }
        for (uint8_t i = 0; i < kFskFreqChoiceCount; ++i) {
            if (frequency.equals(String(kFskFreqChoices[i].mhz, 3))) {
                selectFskFrequency(i);
                return;
            }
        }
        uint8_t newIndex = 0;
        if (currentMode == RadioMode::SniffFsk || !parseFrequencyToIndex(frequency, newIndex)) {
            Serial.println(F("[CC1101] Unsupported frequency. Use freq list for FSK presets."));
            return;
        }

        currentFreqIndex = newIndex;
        if (reinitializeRadioForCurrentMode()) {
            Serial.print(F("[CC1101] Frequency switched to "));
            Serial.print(currentFrequencyMHz(), 3);
            Serial.println(F(" MHz."));
        }
        return;
    }

    Serial.print(F("[CC1101] Unknown command: "));
    Serial.println(line);
    printHelp();
}

void pollSerialCommands()
{
    for (size_t i = 0; i < kSerialCommandLimit && Serial.available(); ++i) {
        const int ch = Serial.read();
        if (ch < 0) {
            return;
        }
        if (ch == '\r' || ch == '\n') {
            if (discardSerialCommand) {
                Serial.println(F("[CC1101] Serial command too long."));
            } else if (serialCommandLine.length() != 0) {
                handleCommand(serialCommandLine);
            }
            serialCommandLine = "";
            discardSerialCommand = false;
            return;
        }
        if (!discardSerialCommand) {
            if (ch == '\b' || ch == 127) {
                if (serialCommandLine.length() != 0) {
                    serialCommandLine.remove(serialCommandLine.length() - 1);
                }
            } else if (serialCommandLine.length() == kSerialCommandLimit ||
                       !serialCommandLine.concat(static_cast<char>(ch))) {
                discardSerialCommand = true;
            }
        }
    }
}

void handleBurstTransmit()
{
    if (currentMode != RadioMode::BurstTransmit) {
        return;
    }

    const unsigned long now = millis();
    if (lastBurstAtMs != 0U && (now - lastBurstAtMs) < kBurstIntervalMs) {
        return;
    }

    lastBurstAtMs = now;
    const String payload = burstPrefix + " #" + String(burstCounter++);
    (void)sendOnePacket(payload, false);
    screenDirty = true;
}

void cycleFrequency()
{
    if (currentMode == RadioMode::SniffFsk) {
        selectFskFrequency((fskFreqIndex + 1U) % kFskFreqChoiceCount);
        return;
    }
    currentFreqIndex = (currentFreqIndex + 1U) % kFreqChoiceCount;
    Serial.print(F("[CC1101] USER key -> freq "));
    Serial.println(currentFrequencyLabel());
    (void)reinitializeRadioForCurrentMode();
}

void toggleMode()
{
    switch (currentMode) {
        case RadioMode::Receive:
            enterBurstTransmitMode();
            break;
        case RadioMode::BurstTransmit:
            (void)enterSniffMode();
            break;
        case RadioMode::SniffOok:
            (void)enterSniffMode(RadioMode::SniffFsk);
            break;
        case RadioMode::SniffFsk:
        default:
            (void)enterReceiveMode();
            break;
    }
}
}  // namespace

void init()
{
    currentMode = RadioMode::Receive;
    currentFreqIndex = 1;
    lastBurstAtMs = 0;
    burstCounter = 0;
    rxCounter = 0;
    burstPrefix = kDefaultTxPrefix;
    serialCommandLine = "";
    discardSerialCommand = false;
    lastRxPayload = "";
    lastRxRssi = 0.0f;
    lastRxLqi = 0;
    hasLastRx = false;
    radioReady = false;
    screenDirty = true;
    needFullRedraw = true;
    needSniffStatsRedraw = false;
    backFocused = false;
    encSnapshot = g.encRaw;
    lastDrawMs = 0;

    ledEffect = LedEffect::None;
    ledEffectUntilMs = 0;
    ledDirty = true;
    strip.begin();
    strip.setBrightness(255);
    setStripColor(0, 0, 0);

    totalEdges = 0;
    burstCount = 0;
    currentBurstPulses = 0;
    currentBurstMinUs = 0;
    currentBurstMaxUs = 0;
    lastBurstPulses = 0;
    lastBurstMinUs = 0;
    lastBurstMaxUs = 0;
    lastBurstShortUs = 0;
    lastBurstLongUs = 0;
    lastEdgeAtMs = 0;
    lastSniffDrawMs = 0;
    inBurst = false;

    radioReady = initRadio();
    if (!radioReady) {
        Serial.println(F("[CC1101] Radio init failed."));
    } else if (!enterReceiveMode()) {
        Serial.println(F("[CC1101] Failed to enter RX mode."));
        radioReady = false;
    }

    printStatus();
    printHelp();
}

void update()
{
    if (updateBinaryBackFocus(encSnapshot, backFocused)) {
        needFullRedraw = true;
        screenDirty = true;
    }

    pollSerialCommands();

    if (takeUserButton() && !backFocused) {
        cycleFrequency();
    }

    if (takeEncoderButton()) {
        if (backFocused) {
            requestExitSubPage();
            return;
        }
        toggleMode();
    }

    if (radioReady) {
        handleReceivedPacket();
        handleBurstTransmit();
        drainSniffBuffer();
    }

    checkLedTimeout();
    updateLeds();
}

void render()
{
    const uint32_t now = millis();
    if (!screenDirty || (lastDrawMs != 0 && (now - lastDrawMs) < kFrameMs)) {
        return;
    }

    gSubPageGfx.beginFrame();
    redrawAll();
    gSubPageGfx.endFrame();
    screenDirty = false;
    lastDrawMs = now;
}

void deinit()
{
    if (currentMode == RadioMode::SniffFsk) {
        currentMode = RadioMode::Receive;
        leaveSniffMode(true);
    }
    detachInterrupt(digitalPinToInterrupt(BOARD_LORA_IO0));
    detachInterrupt(digitalPinToInterrupt(BOARD_LORA_IO2));
    radio.clearPacketReceivedAction();
    radio.clearPacketSentAction();
    (void)radio.finishReceive();
    (void)radio.finishTransmit();
    (void)radio.standby();
    setStripColor(0, 0, 0);
    board_spi_deselect_all();
}

bool probeHardware(String& reason)
{
    reason = "";
    const bool ok = initRadio();

    detachInterrupt(digitalPinToInterrupt(BOARD_LORA_IO0));
    detachInterrupt(digitalPinToInterrupt(BOARD_LORA_IO2));
    radio.clearPacketReceivedAction();
    radio.clearPacketSentAction();
    (void)radio.finishReceive();
    (void)radio.finishTransmit();
    (void)radio.sleep();
    radioReady = false;
    board_spi_deselect_all();

    if (!ok) {
        reason = "Optional module missing or SPI comm failed";
    }
    return ok;
}

void setMaxDutyCycle(const uint8_t percent)
{
    maxDutyCycle = percent;
}

TxResult salusTxFailure()
{
    const int16_t version = radio.getChipVersion();
    if (version == RADIOLIB_CC1101_VERSION_CURRENT || version == RADIOLIB_CC1101_VERSION_LEGACY ||
        version == RADIOLIB_CC1101_VERSION_CLONE || version == RADIOLIB_CC1101_VERSION_CLONE2) {
        return TxResult::Failed;
    }
    radioReady = false;
    return TxResult::RadioUnavailable;
}

// Transmits raw Salus frame bytes. The CC1101 prepends the sync word during
// TX, so the sync word is set to 0xAAAA and airBytes carries the third
// preamble byte followed by the payload. The packet-mode sync word is
// restored afterwards. Modulation settings come from the caller so the
// Salus menu can tune them on the device.
TxResult sendSalusFrame(const uint8_t* airBytes, uint8_t length, float freqMHz,
                        float baudKbps, float devKHz, const bool cancelHeat)
{
    if (!reserveAirtime(freqMHz, kSalusTxRepeats * reservePacketMs(length, baudKbps), cancelHeat)) {
        return TxResult::BudgetFull;
    }
    if (!radioReady) {
        radioReady = initRadio();
        if (!radioReady) {
            Serial.println(F("[CC1101] Radio init failed for Salus TX."));
            return TxResult::RadioUnavailable;
        }
    }

    detachInterrupt(digitalPinToInterrupt(BOARD_LORA_IO0));
    detachInterrupt(digitalPinToInterrupt(BOARD_LORA_IO2));
    radio.clearPacketReceivedAction();
    radio.clearPacketSentAction();
    (void)radio.finishReceive();

    // 868 MHz uses a different RF path than the packet-mode frequencies.
    if (!setRfPathForFrequencyIndex(k868MHzRfPath)) {
        Serial.println(F("[CC1101] RF path switch failed for Salus TX."));
        return TxResult::Failed;
    }

    board_spi_deselect_all();
    if (radio.setFrequency(freqMHz) != RADIOLIB_ERR_NONE ||
        radio.setOOK(false) != RADIOLIB_ERR_NONE ||
        radio.setBitRate(baudKbps) != RADIOLIB_ERR_NONE ||
        radio.setFrequencyDeviation(devKHz) != RADIOLIB_ERR_NONE ||
        radio.setSyncWord(0xAA, 0xAA) != RADIOLIB_ERR_NONE) {
        Serial.println(F("[CC1101] Salus TX setup failed."));
        return salusTxFailure();
    }

    Serial.printf("[CC1101] Salus TX cfg: %.3f MHz, %g kbps, %g kHz dev\n",
                  freqMHz, baudKbps, devKHz);
    Serial.print(F("[CC1101] Salus TX -> AAAA "));
    for (uint8_t i = 0; i < length; ++i) {
        Serial.printf("%02X", airBytes[i]);
        Serial.print(i + 1 == length ? "" : " ");
    }
    Serial.println();

    // The real thermostat repeats its burst roughly every 50 ms; repeat the
    // frame a few times so the boiler receiver has multiple chances to latch.
    int state = RADIOLIB_ERR_NONE;
    for (uint8_t i = 0; i < kSalusTxRepeats; ++i) {
        const uint32_t startedUs = micros();
        state = radio.transmit(airBytes, length);
        recordTransmission(freqMHz, startedUs);
        if (state != RADIOLIB_ERR_NONE) {
            Serial.print(F("[CC1101] Salus TX failed, code "));
            Serial.println(state);
            break;
        }
        if (i + 1 < kSalusTxRepeats) {
            delay(20);
        }
    }
    if (state == RADIOLIB_ERR_NONE) {
        Serial.print(F("[CC1101] Salus TX success, "));
        Serial.print(kSalusTxRepeats);
        Serial.println(F(" repeats."));
        triggerLedEffect(LedEffect::TxFlash);
    }

    (void)radio.setSyncWord(kSyncWordHigh, kSyncWordLow);
    (void)radio.standby();
    (void)setRfPathForFrequencyIndex(currentFreqIndex);
    board_spi_deselect_all();
    return state == RADIOLIB_ERR_NONE ? TxResult::Sent : salusTxFailure();
}

}  // namespace page_cc1101
