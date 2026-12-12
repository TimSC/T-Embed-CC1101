#pragma once

#include <vector>

namespace page_wifi {

namespace {
enum class WiFiState : uint8_t {
    Idle = 0,
    Scanning,
    Connecting,
    Connected,
    NoTarget,
    Failed,
};

constexpr uint32_t kFrameMs = 80;
constexpr uint32_t kConnTimeoutMs = 15000;
constexpr uint32_t kStatusRefreshMs = 250;
constexpr uint32_t kConnectedRefreshMs = 1000;
constexpr uint32_t kRetryMs = 30000;
constexpr uint32_t kScanSettleMs = 80;
constexpr uint8_t kProfileCount = 2;
constexpr const char* kProfileKeys[kProfileCount] = {"wifi1", "wifi2"};

struct Profile {
    char ssid[33];
    char password[65];
};
enum class Input : uint8_t { Command, Ssid, Password };
enum class Screen : uint8_t { Status, Networks, Password, SaveProfile };
struct Network {
    String ssid;
    int32_t rssi;
    bool secured;
};

constexpr const char* kPasswordGroups[] = {
    "abcdefghijklmnopqrstuvwxyz",
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ",
    "0123456789",
    R"chars( !"#$%&'()*+,-./:;<=>?@[\]^_`{|}~)chars",
};
constexpr const char* kPasswordGroupLabels[] = {"Lowercase", "Uppercase", "Numbers", "Symbols", "Actions"};
constexpr size_t kPasswordActions = sizeof(kPasswordGroups) / sizeof(kPasswordGroups[0]);
constexpr const char* kPasswordActionLabels[] = {"Done", "Delete last", "Cancel"};

Profile profiles[kProfileCount]{};
Profile draft{};
Profile menuProfile{};
std::vector<Network> networks;
Screen screen = Screen::Status;
size_t networkCursor = 0;
size_t passwordGroup = 0;
size_t passwordCursor = 0;
size_t passwordLength = 0;
size_t saveSlot = 0;
bool selectedNetworkSecured = false;
const char* setupError = nullptr;
Input input = Input::Command;
uint8_t inputSlot = 0;
char inputLine[80]{};
size_t inputLength = 0;
bool inputOverflow = false;
bool scanInProgress = false;
bool scanRequested = false;
bool scanStarted = false;
const char* scanMessage = nullptr;
bool reconnectRequested = false;
uint32_t retryStartedMs = 0;

WiFiState state = WiFiState::Idle;
bool backFocused = false;
bool screenDirty = true;
uint32_t scanStartedMs = 0;
uint32_t connectStartedMs = 0;
uint32_t lastStatusTickMs = 0;
uint32_t lastConnectedRefreshMs = 0;
uint32_t lastDrawMs = 0;
int32_t encSnapshot = 0;
int scanCount = 0;
String ap0 = "-";
String ap1 = "-";
String ap2 = "-";
int32_t rssi0 = INT32_MIN;
String targetSsid = "-";
String connectedSsid = "-";
String connectedIp = "-";
int32_t targetRssi = INT32_MIN;
int32_t connectedRssi = INT32_MIN;
uint8_t connectAttempt = 0;
uint8_t connectTargetCount = 0;
uint8_t connectSlots[kProfileCount]{};
int32_t connectRssis[kProfileCount]{};

String clipLine(String text, const uint8_t maxChars)
{
    if (text.length() <= maxChars) {
        return text;
    }
    return text.substring(0, maxChars - 3) + "...";
}

String apLine(const int index)
{
    if (index < 0 || index >= scanCount) {
        return "-";
    }
    String line = WiFi.SSID(index) + "  " + String(WiFi.RSSI(index)) + " dBm";
    if (line.length() > 42) {
        line = line.substring(0, 39) + "...";
    }
    return line;
}

int32_t rssiForKnown(const char* ssid)
{
    for (int index = 0; index < scanCount; ++index) {
        if (WiFi.SSID(index) == ssid) {
            return WiFi.RSSI(index);
        }
    }
    return INT32_MIN;
}

bool hasProfiles()
{
    for (const auto& profile : profiles) {
        if (profile.ssid[0] != '\0') {
            return true;
        }
    }
    return false;
}

void setDisconnected(const WiFiState next)
{
    state = next;
    retryStartedMs = millis();
    connectedSsid = connectedIp = "-";
    connectedRssi = INT32_MIN;
    screenDirty = true;
}

void beginConnectAttempt(const uint8_t attemptIndex)
{
    if (attemptIndex >= connectTargetCount) {
        WiFi.disconnect(false);
        setDisconnected(WiFiState::Failed);
        Serial.println(F("[WiFi] Connection failed. Retrying in 30 seconds."));
        return;
    }

    const Profile& profile = profiles[connectSlots[attemptIndex]];
    connectAttempt = attemptIndex;
    targetSsid = profile.ssid;
    targetRssi = connectRssis[attemptIndex];
    connectStartedMs = millis();
    lastStatusTickMs = 0;
    state = WiFiState::Connecting;
    screenDirty = true;

    WiFi.disconnect(false);
    Serial.printf("[WiFi] Trying %s.\n", targetSsid.c_str());
    WiFi.begin(profile.ssid, profile.password);
}

void prepareKnownConnections(const bool scanSucceeded)
{
    connectTargetCount = 0;
    for (uint8_t slot = 0; slot < kProfileCount; ++slot) {
        if (profiles[slot].ssid[0] == '\0') {
            continue;
        }
        uint8_t index = connectTargetCount++;
        const int32_t rssi = scanSucceeded ? rssiForKnown(profiles[slot].ssid) : INT32_MIN;
        while (index > 0 && rssi > connectRssis[index - 1]) {
            connectRssis[index] = connectRssis[index - 1];
            connectSlots[index] = connectSlots[index - 1];
            --index;
        }
        connectSlots[index] = slot;
        connectRssis[index] = rssi;
    }
    WiFi.scanDelete();
    if (connectTargetCount == 0) {
        setDisconnected(WiFiState::NoTarget);
    } else {
        beginConnectAttempt(0);
    }
}

void startScan()
{
    if (scanInProgress) {
        return;
    }
    if (state == WiFiState::Connecting) {
        scanRequested = true;
        screenDirty = true;
        return;
    }
    scanRequested = false;
    screenDirty = true;
    if (!WiFi.mode(WIFI_STA)) {
        scanMessage = "Could not start WiFi";
        Serial.println(F("[WiFi] Could not enable station mode for scanning."));
        if (state != WiFiState::Connected) {
            setDisconnected(hasProfiles() ? WiFiState::Failed : WiFiState::NoTarget);
        }
        return;
    }
    // BLE remains initialized after leaving the BLE page. Keep modem sleep on for coexistence.
    WiFi.setSleep(true);
    scanStartedMs = millis();
    lastStatusTickMs = scanStartedMs;
    scanInProgress = true;
    scanStarted = false;
    scanMessage = nullptr;
    if (state != WiFiState::Connected) {
        state = WiFiState::Scanning;
    }
}

void resetInput()
{
    input = Input::Command;
    inputLength = 0;
    inputOverflow = false;
    memset(inputLine, 0, sizeof(inputLine));
    draft = {};
}

bool storeProfile(const uint8_t slot, const Profile& profile)
{
    if (!gPrefsReady || gPrefs.putBytes(kProfileKeys[slot], &profile, sizeof(profile)) != sizeof(profile)) {
        Serial.println(F("[WiFi] Could not save profile."));
        return false;
    }
    profiles[slot] = profile;
    reconnectRequested = true;
    Serial.printf("[WiFi] Profile %u %s.\n", static_cast<unsigned>(slot + 1),
                  profile.ssid[0] ? "saved" : "cleared");
    return true;
}

bool validPasswordLength(const size_t length)
{
    return length == 0 || (length >= 8 && length < sizeof(Profile::password));
}

void handleInput(const char* line)
{
    if (strcmp(line, "wifi cancel") == 0) {
        resetInput();
        Serial.println(F("[WiFi] Entry cancelled."));
        return;
    }
    const size_t length = strlen(line);
    if (input == Input::Ssid) {
        if (length == 0 || length >= sizeof(draft.ssid)) {
            Serial.println(F("[WiFi] Enter an SSID of 1-32 bytes."));
            return;
        }
        memcpy(draft.ssid, line, length + 1);
        input = Input::Password;
        Serial.println(F("[WiFi] Enter password, or an empty line for an open network."));
        return;
    }
    if (input == Input::Password) {
        if (!validPasswordLength(length)) {
            Serial.println(F("[WiFi] Enter an empty password or 8-64 bytes."));
            return;
        }
        memcpy(draft.password, line, length + 1);
        storeProfile(inputSlot, draft);
        resetInput();
        return;
    }
    if (strcmp(line, "wifi list") == 0) {
        for (uint8_t i = 0; i < kProfileCount; ++i) {
            Serial.printf("[WiFi] %u  %s\n", static_cast<unsigned>(i + 1),
                          profiles[i].ssid[0] ? profiles[i].ssid : "(empty)");
        }
        return;
    }

    if (strcmp(line, "wifi set 1") == 0 || strcmp(line, "wifi set 2") == 0) {
        inputSlot = line[length - 1] - '1';
        input = Input::Ssid;
        Serial.println(F("[WiFi] Enter SSID. Type wifi cancel to abort."));
    } else if (strcmp(line, "wifi clear 1") == 0 || strcmp(line, "wifi clear 2") == 0) {
        storeProfile(line[length - 1] - '1', Profile{});
    } else if (length != 0) {
        Serial.println(F("[WiFi] Use wifi list, wifi set 1|2, or wifi clear 1|2."));
    }
}

void pollSerial()
{
    static bool skipLf = false;
    for (size_t i = 0; i < sizeof(inputLine) && Serial.available(); ++i) {
        const int ch = Serial.read();
        if (ch < 0) {
            return;
        }
        if (ch == '\n' && skipLf) {
            skipLf = false;
            continue;
        }
        skipLf = ch == '\r';
        if (ch == '\r' || ch == '\n') {
            if (inputOverflow) {
                Serial.println(F("[WiFi] Input too long. Try again."));
            } else {
                inputLine[inputLength] = '\0';
                handleInput(inputLine);
            }
            inputLength = 0;
            inputOverflow = false;
            memset(inputLine, 0, sizeof(inputLine));
            return;
        }
        if (ch == '\b' || ch == 127) {
            if (inputLength > 0 && !inputOverflow) {
                --inputLength;
            }
        } else if (inputLength == sizeof(inputLine) - 1) {
            inputOverflow = true;
        } else if (ch >= 32) {
            inputLine[inputLength++] = static_cast<char>(ch);
        }
    }
}

void collectNetworks()
{
    const String focused = networkCursor < networks.size() ? networks[networkCursor].ssid : String();
    networks.clear();
    // Arduino's scan-result accessors take an 8-bit index.
    for (int i = 0; i < scanCount && i < 256; ++i) {
        const String ssid = WiFi.SSID(i);
        if (ssid.isEmpty() || ssid.length() >= sizeof(menuProfile.ssid)) {
            continue;
        }
        const Network candidate{ssid, WiFi.RSSI(i), WiFi.encryptionType(i) != WIFI_AUTH_OPEN};
        auto existing = networks.begin();
        while (existing != networks.end() && existing->ssid != ssid) {
            ++existing;
        }
        if (existing == networks.end()) {
            networks.push_back(candidate);
        } else if ((candidate.secured && !existing->secured) ||
                   (candidate.secured == existing->secured && candidate.rssi > existing->rssi)) {
            *existing = candidate;
        }
    }
    networkCursor = 0;
    for (size_t i = 0; i < networks.size(); ++i) {
        if (networks[i].ssid == focused) {
            networkCursor = i;
            break;
        }
    }
}

void chooseSaveSlot()
{
    saveSlot = 0;
    for (uint8_t i = 0; i < kProfileCount; ++i) {
        if (strcmp(profiles[i].ssid, menuProfile.ssid) == 0) {
            saveSlot = i;
            break;
        }
        if (profiles[saveSlot].ssid[0] != '\0' && profiles[i].ssid[0] == '\0') {
            saveSlot = i;
        }
    }
    screen = Screen::SaveProfile;
}

size_t moveSelection(const size_t cursor, const int32_t delta, const int32_t count)
{
    return (static_cast<int32_t>(cursor) + delta % count + count) % count;
}

void updateSetup(const int32_t delta, const bool press, const bool user)
{
    if (delta == 0 && !press && !user) {
        return;
    }
    setupError = nullptr;
    screenDirty = true;

    if (screen == Screen::Networks) {
        if (user) {
            screen = Screen::Status;
            return;
        }
        networkCursor = moveSelection(networkCursor, delta, networks.size() + 1);
        if (!press) {
            return;
        }
        if (networkCursor == networks.size()) {
            startScan();
            return;
        }
        const Network& network = networks[networkCursor];
        menuProfile = {};
        network.ssid.toCharArray(menuProfile.ssid, sizeof(menuProfile.ssid));
        selectedNetworkSecured = network.secured;
        passwordLength = passwordGroup = passwordCursor = 0;
        if (network.secured) {
            screen = Screen::Password;
        } else {
            chooseSaveSlot();
        }
    } else if (screen == Screen::Password) {
        if (user) {
            passwordGroup = (passwordGroup + 1) % (kPasswordActions + 1);
            passwordCursor = 0;
        }
        const bool actions = passwordGroup == kPasswordActions;
        const size_t count = actions ? sizeof(kPasswordActionLabels) / sizeof(kPasswordActionLabels[0])
                                     : strlen(kPasswordGroups[passwordGroup]);
        passwordCursor = moveSelection(passwordCursor, delta, count);
        if (!press) {
            return;
        }
        if (!actions) {
            if (passwordLength + 1 == sizeof(menuProfile.password)) {
                setupError = "Password is full";
            } else {
                menuProfile.password[passwordLength++] = kPasswordGroups[passwordGroup][passwordCursor];
                menuProfile.password[passwordLength] = '\0';
            }
        } else if (passwordCursor == 0) {
            if (passwordLength != 0 && validPasswordLength(passwordLength)) {
                chooseSaveSlot();
            } else {
                setupError = "Enter at least 8 characters";
            }
        } else if (passwordCursor == 1) {
            if (passwordLength != 0) {
                menuProfile.password[--passwordLength] = '\0';
            }
        } else {
            menuProfile = {};
            screen = Screen::Networks;
        }
    } else if (user) {
        screen = selectedNetworkSecured ? Screen::Password : Screen::Networks;
    } else {
        saveSlot = moveSelection(saveSlot, delta, kProfileCount);
        if (press) {
            if (storeProfile(saveSlot, menuProfile)) {
                menuProfile = {};
                screen = Screen::Status;
            } else {
                setupError = "Could not save Wi-Fi profile";
            }
        }
    }
}

template <typename Canvas>
void drawBackButton(Canvas& gfx, const bool selected)
{
    const int16_t w = 58;
    const int16_t h = 14;
    const int16_t x = gfx.width() - w - 6;
    const int16_t y = gfx.height() - kFooterH + 2;
    const uint16_t bg = selected ? TFT_WHITE : TFT_DARKGREY;
    const uint16_t fg = selected ? TFT_BLACK : TFT_LIGHTGREY;

    gfx.fillRoundRect(x, y, w, h, 5, bg);
    gfx.drawRoundRect(x, y, w, h, 5, selected ? TFT_YELLOW : 0x52AA);
    gfx.setTextColor(fg, bg);
    gfx.drawCentreString("BACK", x + w / 2, y + 3, 1);
}

template <typename Canvas>
void drawHeader(Canvas& gfx, const char* title = "WiFi")
{
    gfx.fillRect(0, 0, gfx.width(), kHeaderH, TFT_NAVY);
    gfx.setTextDatum(TL_DATUM);
    gfx.setTextColor(TFT_WHITE, TFT_NAVY);
    gfx.drawString(title, kMargin, 5, 2);
    gfx.setTextDatum(TR_DATUM);
    gfx.setTextColor(TFT_CYAN, TFT_NAVY);
    gfx.drawString("Factory", gfx.width() - kMargin, 7, 1);
    gfx.setTextDatum(TL_DATUM);
}

template <typename Canvas>
void drawFooter(Canvas& gfx)
{
    const int16_t y = gfx.height() - kFooterH;
    gfx.fillRect(0, y, gfx.width(), kFooterH, TFT_DARKGREY);
    gfx.setTextDatum(TL_DATUM);
    gfx.setTextColor(TFT_WHITE, TFT_DARKGREY);
    gfx.drawString(backFocused ? "BOOT=back" : "BOOT=select network  USER=rescan", kMargin, y + 4, 1);
    drawBackButton(gfx, backFocused);
}

template <typename Canvas>
void drawStatusPill(Canvas& gfx, const char* label, const bool ok, const int16_t x, const int16_t y)
{
    const uint16_t bg = ok ? kPassBg : kFailBg;
    const uint16_t fg = ok ? TFT_GREEN : TFT_RED;
    gfx.fillRoundRect(x, y, 72, 20, 6, bg);
    gfx.drawRoundRect(x, y, 72, 20, 6, ok ? TFT_DARKGREEN : TFT_MAROON);
    gfx.setTextColor(fg, bg);
    gfx.drawCentreString(label, x + 36, y + 5, 1);
}

template <typename Canvas>
void drawMeter(Canvas& gfx, const int16_t x, const int16_t y, const int16_t w, const int16_t h,
               const uint16_t value, const uint16_t maxValue, const uint16_t color)
{
    const uint16_t clipped = min<uint16_t>(value, maxValue);
    const int16_t fillW = maxValue == 0 ? 0 : static_cast<int16_t>((static_cast<uint32_t>(w - 4) * clipped) / maxValue);
    gfx.fillRoundRect(x, y, w, h, 5, 0x2104);
    gfx.drawRoundRect(x, y, w, h, 5, kUiEdge);
    gfx.fillRoundRect(x + 2, y + 2, fillW, h - 4, 4, color);
}

template <typename Canvas>
void drawUi(Canvas& gfx)
{
    gfx.fillScreen(kUiBg);
    drawHeader(gfx);
    drawFooter(gfx);

    const bool ok = state == WiFiState::Connected;
    const char* pillText = "SCAN";
    if (state == WiFiState::Connecting) {
        pillText = "TRY";
    } else if (state == WiFiState::Connected) {
        pillText = "JOINED";
    } else if (state == WiFiState::NoTarget) {
        pillText = "IDLE";
    } else if (state == WiFiState::Failed) {
        pillText = "FAIL";
    }
    drawStatusPill(gfx, pillText, ok, 8, 34);

    gfx.setTextColor(TFT_WHITE, kUiBg);
    if (state == WiFiState::Scanning) {
        gfx.drawString(String("Scanning... ") + ((millis() - scanStartedMs) / 1000U) + "s", 88, 38, 2);
    } else if (state == WiFiState::Connecting) {
        gfx.drawString("Trying: " + clipLine(targetSsid, 18), 88, 38, 2);
    } else if (state == WiFiState::Connected) {
        gfx.drawString("Connected: " + clipLine(connectedSsid, 14), 88, 38, 2);
    } else if (scanMessage != nullptr && state != WiFiState::Connected && state != WiFiState::Connecting) {
        gfx.drawString(scanMessage, 88, 38, 2);
    } else if (state == WiFiState::NoTarget) {
        gfx.drawString("No saved Wi-Fi profiles", 88, 38, 2);
    } else if (state == WiFiState::Failed) {
        gfx.drawString("Known AP connect fail", 88, 38, 2);
    } else {
        gfx.drawString(String("Networks: ") + scanCount, 88, 38, 2);
    }

    gfx.setTextColor(TFT_GREEN, kUiBg);
    gfx.drawString("1 " + ap0, 8, 74, 1);
    gfx.setTextColor(TFT_CYAN, kUiBg);
    gfx.drawString("2 " + ap1, 8, 96, 1);
    gfx.setTextColor(TFT_YELLOW, kUiBg);
    gfx.drawString("3 " + ap2, 8, 118, 1);

    int32_t meterRssi = rssi0;
    gfx.fillRect(0, 128, gfx.width(), 24, kUiBg);

    if (state == WiFiState::Connecting && targetRssi > INT32_MIN) {
        gfx.setTextColor(TFT_WHITE, kUiBg);
        gfx.drawString(String("Target: ") + clipLine(targetSsid, 16), 8, 132, 1);
        meterRssi = targetRssi;
    } else if (state == WiFiState::Connected && connectedRssi > INT32_MIN) {
        gfx.setTextColor(TFT_WHITE, kUiBg);
        gfx.drawString(String("RSSI: ") + connectedRssi + " dBm", 8, 132, 1);
        gfx.drawString("IP: " + clipLine(connectedIp, 23), 8, 142, 1);
        meterRssi = connectedRssi;
    } else if (state == WiFiState::NoTarget) {
        gfx.setTextColor(TFT_WHITE, kUiBg);
        gfx.drawString("Press BOOT to select a network", 8, 136, 1);
    } else if (state == WiFiState::Failed) {
        gfx.setTextColor(TFT_WHITE, kUiBg);
        gfx.drawString("Auto retry  |  USER to rescan", 8, 136, 1);
    } else if (rssi0 > INT32_MIN) {
        gfx.setTextColor(TFT_WHITE, kUiBg);
        gfx.drawString(String("Top RSSI: ") + rssi0 + " dBm", 8, 136, 1);
    }

    if (meterRssi > INT32_MIN) {
        drawMeter(gfx, 206, 138, 106, 10, static_cast<uint16_t>(max<int32_t>(0, meterRssi + 100)), 70,
                  state == WiFiState::Connected ? TFT_GREEN : TFT_CYAN);
    }
}
template <typename Canvas>
void drawSetupRow(Canvas& gfx, const String& label, const int16_t y, const bool selected)
{
    const uint16_t bg = selected ? TFT_CYAN : kUiBg;
    gfx.fillRect(kMargin, y, gfx.width() - 2 * kMargin, 20, bg);
    gfx.setTextColor(selected ? TFT_BLACK : TFT_WHITE, bg);
    gfx.drawString(label, kMargin + 4, y + 2, 2);
}

template <typename Canvas>
void drawSetupUi(Canvas& gfx)
{
    gfx.fillScreen(kUiBg);
    const char* footer;
    if (screen == Screen::Networks) {
        drawHeader(gfx, "Select Network");
        constexpr size_t rows = 5;
        const size_t first = networkCursor / rows * rows;
        for (size_t i = first; i < first + rows && i <= networks.size(); ++i) {
            const int16_t y = 29 + 23 * (i - first);
            if (i == networks.size()) {
                const char* label = scanInProgress ? "Scanning..." :
                    scanRequested ? "Scan queued..." : "Scan again";
                drawSetupRow(gfx, label, y, i == networkCursor);
            } else {
                const Network& network = networks[i];
                const String label = clipLine(network.ssid, 23) + (network.secured ? "  [Password]" : "  [Open]");
                drawSetupRow(gfx, label, y, i == networkCursor);
            }
        }
        if (scanMessage != nullptr) {
            gfx.setTextColor(TFT_YELLOW, kUiBg);
            gfx.drawString(scanMessage, kMargin, 143, 1);
        }
        footer = "TURN=select  BOOT=open  USER=back";
    } else if (screen == Screen::Password) {
        drawHeader(gfx, "WiFi Password");
        gfx.setTextColor(TFT_WHITE, kUiBg);
        gfx.drawString(clipLine(String(menuProfile.ssid), 30), kMargin, 30, 2);
        gfx.drawString(String("Entered: ") + passwordLength, kMargin, 52, 2);
        gfx.drawString(kPasswordGroupLabels[passwordGroup], kMargin, 75, 2);
        if (passwordGroup == kPasswordActions) {
            drawSetupRow(gfx, kPasswordActionLabels[passwordCursor], 98, true);
        } else {
            const char key[] = {kPasswordGroups[passwordGroup][passwordCursor], '\0'};
            drawSetupRow(gfx, key[0] == ' ' ? "Space" : key, 98, true);
        }
        footer = "TURN=choose  BOOT=enter  USER=group";
    } else {
        drawHeader(gfx, "Save WiFi Profile");
        gfx.setTextColor(TFT_WHITE, kUiBg);
        gfx.drawString(clipLine(String(menuProfile.ssid), 30), kMargin, 30, 2);
        for (uint8_t i = 0; i < kProfileCount; ++i) {
            const String name = profiles[i].ssid[0] ? clipLine(String(profiles[i].ssid), 22) : "Empty";
            drawSetupRow(gfx, String("Profile ") + (i + 1) + ": " + name, 56 + 25 * i, i == saveSlot);
        }
        footer = "TURN=select  BOOT=save  USER=back";
    }

    if (setupError) {
        gfx.setTextColor(TFT_YELLOW, kUiBg);
        gfx.drawString(setupError, kMargin, 130, 2);
    }
    const int16_t y = gfx.height() - kFooterH;
    gfx.fillRect(0, y, gfx.width(), kFooterH, TFT_DARKGREY);
    gfx.setTextColor(TFT_WHITE, TFT_DARKGREY);
    gfx.drawString(footer, kMargin, y + 4, 1);
}
}  // namespace

void begin()
{
    WiFi.persistent(false);
    WiFi.setAutoReconnect(false);
    if (gPrefsReady) {
        for (uint8_t i = 0; i < kProfileCount; ++i) {
            Profile profile{};
            if (gPrefs.getBytesLength(kProfileKeys[i]) == sizeof(profile) &&
                gPrefs.getBytes(kProfileKeys[i], &profile, sizeof(profile)) == sizeof(profile)) {
                profile.ssid[sizeof(profile.ssid) - 1] = '\0';
                profile.password[sizeof(profile.password) - 1] = '\0';
                profiles[i] = profile;
            }
        }
    }
    if (hasProfiles()) {
        startScan();
    } else {
        setDisconnected(WiFiState::NoTarget);
    }
}

void init()
{
    screen = Screen::Status;
    menuProfile = {};
    setupError = nullptr;
    backFocused = false;
    screenDirty = true;
    lastDrawMs = 0;
    encSnapshot = g.encRaw;
    if (state == WiFiState::NoTarget) {
        startScan();
    }
    Serial.println(F("[WiFi] Manage saved profiles with wifi list, wifi set 1|2, or wifi clear 1|2."));
}

void update()
{
    if (screen != Screen::Status) {
        const int32_t delta = takeEncoderDelta(encSnapshot);
        const bool press = takeEncoderButton();
        const bool user = takeUserButton();
        updateSetup(delta, press, user);
        pollSerial();
        return;
    }
    if (updateBinaryBackFocus(encSnapshot, backFocused)) {
        screenDirty = true;
    }

    if (takeUserButton()) {
        startScan();
    }
    if (takeEncoderButton()) {
        if (backFocused) {
            requestExitSubPage();
            return;
        }
        screen = Screen::Networks;
        networkCursor = 0;
        screenDirty = true;
        if (networks.empty()) {
            startScan();
        }
    }
    pollSerial();
}

void tick()
{
    const uint32_t now = millis();
    if (reconnectRequested && !scanInProgress) {
        reconnectRequested = false;
        WiFi.disconnect(false);
        setDisconnected(WiFiState::NoTarget);
        if (hasProfiles()) {
            startScan();
        }
    }

    if (scanRequested && state != WiFiState::Connecting) {
        startScan();
    }
    if (scanInProgress && now - scanStartedMs >= kScanSettleMs) {
        const int result = scanStarted ? WiFi.scanComplete() : WiFi.scanNetworks(true);
        scanStarted = true;
        if (result == WIFI_SCAN_RUNNING) {
            if (now - lastStatusTickMs >= kStatusRefreshMs && state == WiFiState::Scanning) {
                lastStatusTickMs = now;
                screenDirty = true;
            }
        } else {
            scanInProgress = false;
            if (result < 0) {
                scanMessage = "WiFi scan failed";
                Serial.printf("[WiFi] Scan failed (%d).\n", result);
            } else {
                scanCount = result;
                collectNetworks();
                ap0 = apLine(0);
                ap1 = apLine(1);
                ap2 = apLine(2);
                rssi0 = scanCount > 0 ? WiFi.RSSI(0) : INT32_MIN;
                scanMessage = networks.empty() ? "No 2.4 GHz networks found" : nullptr;
                Serial.printf("[WiFi] Scan found %d APs, %u selectable networks.\n",
                              scanCount, static_cast<unsigned>(networks.size()));
            }
            screenDirty = true;
            if (reconnectRequested || WiFi.status() == WL_CONNECTED) {
                WiFi.scanDelete();
            } else {
                prepareKnownConnections(result >= 0);
            }
        }
    }

    if (state == WiFiState::Connecting) {
        if (WiFi.status() == WL_CONNECTED && WiFi.SSID() == targetSsid) {
            connectedSsid = WiFi.SSID();
            connectedIp = WiFi.localIP().toString();
            connectedRssi = WiFi.RSSI();
            lastConnectedRefreshMs = now;
            state = WiFiState::Connected;
            screenDirty = true;
            Serial.printf("[WiFi] Connected: %s, IP %s.\n", connectedSsid.c_str(), connectedIp.c_str());
        } else if (now - connectStartedMs >= kConnTimeoutMs) {
            beginConnectAttempt(connectAttempt + 1U);
        }
    } else if (state == WiFiState::Connected) {
        if (WiFi.status() != WL_CONNECTED) {
            Serial.println(F("[WiFi] Connection lost. Reconnecting."));
            setDisconnected(WiFiState::Scanning);
            startScan();
        } else if (now - lastConnectedRefreshMs >= kConnectedRefreshMs) {
            lastConnectedRefreshMs = now;
            const int32_t newRssi = WiFi.RSSI();
            const String newIp = WiFi.localIP().toString();
            if (newRssi != connectedRssi || newIp != connectedIp) {
                connectedRssi = newRssi;
                connectedIp = newIp;
                screenDirty = true;
            }
        }
    } else if (state == WiFiState::Failed && now - retryStartedMs >= kRetryMs) {
        startScan();
    }
}

void render()
{
    const uint32_t now = millis();
    if (!screenDirty || (lastDrawMs != 0 && (now - lastDrawMs) < kFrameMs)) {
        return;
    }

    board_prepare_display();
    gSubPageGfx.beginFrame();
    if (screen == Screen::Status) {
        drawUi(tft);
    } else {
        drawSetupUi(tft);
    }
    gSubPageGfx.endFrame();
    screenDirty = false;
    lastDrawMs = now;
}

void deinit()
{
    menuProfile = {};
    resetInput();
}

}  // namespace page_wifi
