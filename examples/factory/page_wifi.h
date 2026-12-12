#pragma once

#include <vector>
#include <esp_wifi.h>

namespace page_wifi {

namespace {
enum class WiFiState : uint8_t {
    Idle = 0,
    WaitingForBoot,
    StartingStation,
    Connecting,
    Connected,
    NoTarget,
    Failed,
};

constexpr uint32_t kFrameMs = 80;
constexpr uint32_t kConnTimeoutMs = 15000;
constexpr uint32_t kConnectedRefreshMs = 1000;
constexpr uint32_t kRetryMs = 30000;
constexpr uint32_t kBootConnectDelayMs = 5000;
constexpr uint32_t kScanSettleMs = 80;
constexpr uint32_t kConnectSettleMs = 250;
constexpr uint8_t kProfileCount = 2;
constexpr const char* kProfileKeys[kProfileCount] = {"wifi1", "wifi2"};

struct Profile {
    char ssid[33];
    char password[65];
    uint8_t disabled;
};
enum class Input : uint8_t { Command, Ssid, Password };
enum class Screen : uint8_t { Status, Networks, Password, SaveProfile, Forget, ToggleProfile, ConfirmForget };
struct Network {
    String ssid;
    int32_t rssi;
    bool secured;
};

constexpr char kPasswordChars[] =
    R"chars( abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!"#$%&'()*+,-./:;<=>?@[\]^_`{|}~)chars";
constexpr size_t kPasswordCapacity = sizeof(Profile::password) - 1;
constexpr uint32_t kPasswordHoldMs = 2000;

Profile profiles[kProfileCount]{};
Profile draft{};
Profile menuProfile{};
std::vector<Network> networks;
Screen screen = Screen::Status;
size_t networkCursor = 0;
size_t passwordCursor = 0;
bool passwordBootPending = false;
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
uint32_t bootWaitStartedMs = 0;

WiFiState state = WiFiState::Idle;
constexpr const char* kMenuLabels[] = {
    "Connect to network", "Forget profile", "Enable/disable profile", "Back",
};
size_t menuCursor = 0;
int preferredSlot = -1;
bool screenDirty = true;
uint32_t scanStartedMs = 0;
uint32_t stationEnabledMs = 0;
uint32_t connectStartedMs = 0;
uint32_t lastConnectedRefreshMs = 0;
uint32_t lastDrawMs = 0;
int32_t encSnapshot = 0;
int scanCount = 0;
String targetSsid = "-";
String connectedSsid = "-";
String connectedIp = "-";
int32_t connectedRssi = INT32_MIN;
uint8_t connectAttempt = 0;
uint8_t connectTargetCount = 0;
uint8_t connectSlots[kProfileCount]{};

String clipLine(String text, const uint8_t maxChars)
{
    if (text.length() <= maxChars) {
        return text;
    }
    return text.substring(0, maxChars - 3) + "...";
}

bool hasEnabledProfiles()
{
    for (const auto& profile : profiles) {
        if (profile.ssid[0] != '\0' && !profile.disabled) {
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
    connectStartedMs = millis();
    state = WiFiState::Connecting;
    screenDirty = true;

    if (attemptIndex != 0) {
        WiFi.disconnect(false);
    }
    Serial.printf("[WiFi] Trying profile %u (%s).\n",
                  static_cast<unsigned>(connectSlots[attemptIndex] + 1), targetSsid.c_str());
    // Configure the station through Arduino, then log the result of the
    // actual connection request separately from the asynchronous status.
    const wl_status_t configStatus = WiFi.begin(profile.ssid, profile.password, 0, nullptr, false);
    if (configStatus == WL_CONNECT_FAILED) {
        // begin() can return the previous attempt's status even after setting the new profile.
        wifi_config_t config{};
        if (esp_wifi_get_config(WIFI_IF_STA, &config) != ESP_OK ||
            strncmp(reinterpret_cast<const char*>(config.sta.ssid), profile.ssid, sizeof(config.sta.ssid)) != 0 ||
            strncmp(reinterpret_cast<const char*>(config.sta.password), profile.password,
                    sizeof(config.sta.password)) != 0) {
            Serial.println(F("[WiFi] Station configuration failed."));
            return;
        }
    }
    const esp_err_t result = esp_wifi_connect();
    Serial.printf("[WiFi] esp_wifi_connect: %s (0x%x).\n",
                  esp_err_to_name(result), static_cast<unsigned>(result));
}

bool enableStation()
{
    if (!WiFi.mode(WIFI_STA)) {
        return false;
    }
    // BLE remains initialized after leaving its page. Keep modem sleep enabled for coexistence.
    WiFi.setSleep(true);
    return true;
}

void connectSavedProfiles()
{
    connectTargetCount = 0;
    for (uint8_t slot = 0; slot < kProfileCount; ++slot) {
        if (!profiles[slot].ssid[0] || profiles[slot].disabled) {
            continue;
        }
        if (slot == preferredSlot && connectTargetCount != 0) {
            connectSlots[connectTargetCount++] = connectSlots[0];
            connectSlots[0] = slot;
        } else {
            connectSlots[connectTargetCount++] = slot;
        }
    }
    preferredSlot = -1;
    if (connectTargetCount == 0) {
        setDisconnected(WiFiState::NoTarget);
    } else if (!enableStation()) {
        Serial.println(F("[WiFi] Could not enable station mode for connecting."));
        setDisconnected(WiFiState::Failed);
    } else {
        stationEnabledMs = millis();
        state = WiFiState::StartingStation;
        screenDirty = true;
    }
}

void startScan()
{
    if (scanInProgress) {
        return;
    }
    if (state == WiFiState::StartingStation || state == WiFiState::Connecting) {
        scanRequested = true;
        screenDirty = true;
        return;
    }
    scanRequested = false;
    screenDirty = true;
    if (!enableStation()) {
        scanMessage = "Could not start WiFi";
        Serial.println(F("[WiFi] Could not enable station mode for scanning."));
        return;
    }
    scanStartedMs = millis();
    scanInProgress = true;
    scanStarted = false;
    scanMessage = nullptr;
}

void resetInput()
{
    input = Input::Command;
    inputLength = 0;
    inputOverflow = false;
    memset(inputLine, 0, sizeof(inputLine));
    draft = {};
}

bool storeProfile(const uint8_t slot, const Profile& profile, const bool connect = false)
{
    if (!gPrefsReady || gPrefs.putBytes(kProfileKeys[slot], &profile, sizeof(profile)) != sizeof(profile)) {
        Serial.println(F("[WiFi] Could not save profile."));
        return false;
    }
    profiles[slot] = profile;
    if (connect) {
        preferredSlot = slot;
    }
    if (state == WiFiState::WaitingForBoot && !connect) {
        if (!hasEnabledProfiles()) {
            setDisconnected(WiFiState::NoTarget);
        }
    } else {
        reconnectRequested |= connect || state == WiFiState::StartingStation || state == WiFiState::Connecting ||
            (state == WiFiState::Connected ? slot == connectSlots[connectAttempt] : hasEnabledProfiles());
    }
    screenDirty = true;
    Serial.printf("[WiFi] Profile %u %s.\n", static_cast<unsigned>(slot + 1),
                  !profile.ssid[0] ? "cleared" : profile.disabled ? "disabled" : "enabled");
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
        storeProfile(inputSlot, draft, true);
        resetInput();
        return;
    }
    if (strcmp(line, "wifi list") == 0) {
        for (uint8_t i = 0; i < kProfileCount; ++i) {
            Serial.printf("[WiFi] %u  %s%s\n", static_cast<unsigned>(i + 1),
                          profiles[i].ssid[0] ? profiles[i].ssid : "(empty)",
                          profiles[i].disabled ? " (disabled)" : "");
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
        passwordCursor = 0;
        passwordBootPending = false;
        if (network.secured) {
            screen = Screen::Password;
        } else {
            chooseSaveSlot();
        }
    } else if (screen == Screen::SaveProfile) {
        if (user) {
            screen = selectedNetworkSecured ? Screen::Password : Screen::Networks;
        } else {
            saveSlot = moveSelection(saveSlot, delta, kProfileCount);
            if (press) {
                if (storeProfile(saveSlot, menuProfile, true)) {
                    menuProfile = {};
                    screen = Screen::Status;
                } else {
                    setupError = "Could not save Wi-Fi profile";
                }
            }
        }
    } else if (user) {
        screen = screen == Screen::ConfirmForget ? Screen::Forget : Screen::Status;
    } else if (screen == Screen::ConfirmForget) {
        if (press) {
            if (storeProfile(saveSlot, Profile{})) {
                screen = Screen::Forget;
            } else {
                setupError = "Could not forget Wi-Fi profile";
            }
        }
    } else {
        saveSlot = moveSelection(saveSlot, delta, kProfileCount);
        if (press && profiles[saveSlot].ssid[0]) {
            if (screen == Screen::Forget) {
                screen = Screen::ConfirmForget;
            } else {
                Profile profile = profiles[saveSlot];
                profile.disabled = !profile.disabled;
                if (!storeProfile(saveSlot, profile)) {
                    setupError = "Could not update Wi-Fi profile";
                }
            }
        }
    }
}

void updatePassword(const int32_t delta, const bool press, const bool user)
{
    if (press) {
        passwordBootPending = true;
    }
    const bool finish = passwordBootPending && g.encBtn.pressed &&
                        millis() - g.encBtn.lastChangeMs >= kPasswordHoldMs;
    const bool next = passwordBootPending && !g.encBtn.pressed;
    if (!delta && !user && !finish && !next) {
        return;
    }
    setupError = nullptr;
    screenDirty = true;
    char* password = menuProfile.password;
    if (delta) {
        const char current = password[passwordCursor] ? password[passwordCursor] : ' ';
        const char* letter = strchr(kPasswordChars, current);
        const size_t index = letter ? letter - kPasswordChars : 0;
        password[passwordCursor] = kPasswordChars[moveSelection(index, delta, sizeof(kPasswordChars) - 1)];
    }
    if (finish) {
        passwordBootPending = false;
        size_t length = strlen(password);
        while (length > 0 && password[length - 1] == ' ') {
            password[--length] = '\0';
        }
        if (passwordCursor > length) {
            passwordCursor = length;
        }
        if (length != 0 && validPasswordLength(length)) {
            chooseSaveSlot();
        } else {
            setupError = "Enter at least 8 characters";
        }
    } else if (next) {
        passwordBootPending = false;
        if (passwordCursor + 1 == kPasswordCapacity) {
            setupError = "Password limit reached";
        } else {
            if (!password[passwordCursor]) {
                password[passwordCursor] = ' ';
            }
            ++passwordCursor;
        }
    } else if (user) {
        if (passwordCursor > 0) {
            --passwordCursor;
        } else {
            passwordBootPending = false;
            menuProfile = {};
            screen = Screen::Networks;
        }
    }
}

template <typename Canvas>
void drawHeader(Canvas& gfx, const char* title)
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
void drawFooter(Canvas& gfx, const char* label)
{
    const int16_t y = gfx.height() - kFooterH;
    gfx.fillRect(0, y, gfx.width(), kFooterH, TFT_DARKGREY);
    gfx.setTextDatum(TL_DATUM);
    gfx.setTextColor(TFT_WHITE, TFT_DARKGREY);
    gfx.drawString(label, kMargin, y + 4, 1);
}

template <typename Canvas>
void drawUi(Canvas& gfx)
{
    gfx.fillScreen(kUiBg);
    drawHeader(gfx, "WiFi Settings");
    const int16_t half = gfx.width() / 2;
    gfx.drawFastVLine(half, kHeaderH, gfx.height() - kHeaderH - kFooterH, kUiEdge);
    for (size_t i = 0; i < sizeof(kMenuLabels) / sizeof(kMenuLabels[0]); ++i) {
        const int16_t y = 32 + 27 * i;
        const uint16_t bg = i == menuCursor ? TFT_CYAN : kUiBg;
        gfx.fillRoundRect(kMargin, y, half - 2 * kMargin, 23, 4, bg);
        gfx.setTextColor(i == menuCursor ? TFT_BLACK : TFT_WHITE, bg);
        gfx.drawString(kMenuLabels[i], kMargin + 4, y + 4, 2);
    }

    const int16_t x = half + kMargin;
    const char* status = "Disconnected";
    if (state == WiFiState::Connected) {
        status = scanInProgress ? "Connected / scanning" : "Connected";
    } else if (state == WiFiState::Connecting) {
        status = "Connecting...";
    } else if (state == WiFiState::StartingStation) {
        status = "Starting WiFi...";
    } else if (scanInProgress) {
        status = "Scanning...";
    } else if (state == WiFiState::WaitingForBoot) {
        status = "Waiting to connect";
    } else if (state == WiFiState::Failed) {
        status = "Retry pending";
    }
    gfx.setTextColor(state == WiFiState::Connected ? TFT_GREEN : TFT_CYAN, kUiBg);
    gfx.drawString(status, x, 35, 2);
    gfx.setTextColor(TFT_WHITE, kUiBg);
    if (state == WiFiState::Connected) {
        gfx.drawString(clipLine(connectedSsid, 20), x, 61, 2);
        gfx.drawString(String("IP: ") + connectedIp, x, 87, 2);
        gfx.drawString(String("Signal: ") + connectedRssi + " dBm", x, 113, 2);
    } else if (state == WiFiState::Connecting) {
        gfx.drawString(clipLine(targetSsid, 20), x, 61, 2);
    } else if (!hasEnabledProfiles() && !scanInProgress) {
        gfx.drawString("No enabled profiles", x, 61, 2);
    }
    drawFooter(gfx, "TURN=select  BOOT=open  USER=back");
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
                const bool selected = i == networkCursor;
                const String label = clipLine(network.ssid, 17) + (network.secured ? "  [Secure]" : "  [Open]");
                drawSetupRow(gfx, label, y, selected);

                const uint16_t signalColor = network.rssi >= -60 ? TFT_GREEN :
                    network.rssi >= -75 ? TFT_YELLOW : TFT_ORANGE;
                const int16_t right = gfx.width() - kMargin;
                gfx.fillRoundRect(right - 64, y + 2, 60, 16, 4, TFT_NAVY);
                gfx.setTextColor(signalColor, TFT_NAVY);
                gfx.drawRightString(String(network.rssi) + " dBm", right - 9, y + 6, 1);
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
        constexpr size_t columns = 24;
        constexpr int16_t cellWidth = 12;
        const size_t length = strlen(menuProfile.password);
        for (size_t i = 0; i < length || i <= passwordCursor; ++i) {
            const int16_t x = kMargin + (i % columns) * cellWidth;
            const int16_t y = 55 + (i / columns) * 22;
            const bool focused = i == passwordCursor;
            gfx.setTextColor(focused ? TFT_CYAN : TFT_WHITE, kUiBg);
            const char glyph[] = {menuProfile.password[i], '\0'};
            gfx.drawString(glyph, x, y, 2);
            if (focused) {
                gfx.drawFastHLine(x, y + 17, cellWidth - 2, TFT_CYAN);
            }
        }
        footer = "TURN=char  USER=prev  BOOT=next  HOLD BOOT=done";
    } else if (screen == Screen::ConfirmForget) {
        drawHeader(gfx, "Forget this profile?");
        gfx.setTextColor(TFT_WHITE, kUiBg);
        gfx.drawString(clipLine(String(profiles[saveSlot].ssid), 30), kMargin, 38, 2);
        footer = "BOOT=forget  USER=cancel";
    } else if (screen == Screen::Forget || screen == Screen::ToggleProfile) {
        const bool forgetting = screen == Screen::Forget;
        drawHeader(gfx, forgetting ? "Forget Profile" : "Enable/Disable Profile");
        for (uint8_t i = 0; i < kProfileCount; ++i) {
            const Profile& profile = profiles[i];
            const String label = String(i + 1) + ". " +
                (profile.ssid[0] ? clipLine(String(profile.ssid), 22) : String("Empty"));
            const char* status = !profile.ssid[0] ? "" : profile.disabled ? "  [Disabled]" : "  [Enabled]";
            drawSetupRow(gfx, label + status, 38 + 28 * i, i == saveSlot);
        }
        footer = forgetting ? "TURN=select  BOOT=forget  USER=back" :
                              "TURN=select  BOOT=toggle  USER=back";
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
    drawFooter(gfx, footer);
}
}  // namespace

void begin()
{
    WiFi.persistent(false);
    WiFi.setAutoReconnect(false);
    WiFi.onEvent([](arduino_event_id_t) {
        Serial.println(F("[WiFi] Station started."));
    }, ARDUINO_EVENT_WIFI_STA_START);
    WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t info) {
        const auto reason = static_cast<wifi_err_reason_t>(info.wifi_sta_disconnected.reason);
        Serial.printf("[WiFi] Station disconnected, reason %u (%s).\n",
                      static_cast<unsigned>(reason), WiFi.disconnectReasonName(reason));
    }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
    WiFi.onEvent([](arduino_event_id_t) {
        Serial.println(F("[WiFi] Associated with AP, waiting for IP."));
    }, ARDUINO_EVENT_WIFI_STA_CONNECTED);
    if (gPrefsReady) {
        for (uint8_t i = 0; i < kProfileCount; ++i) {
            Profile profile{};
            const size_t size = gPrefs.getBytesLength(kProfileKeys[i]);
            // Profiles saved before the enable toggle have no disabled byte.
            if ((size == sizeof(profile) || size == offsetof(Profile, disabled)) &&
                gPrefs.getBytes(kProfileKeys[i], &profile, size) == size) {
                profile.ssid[sizeof(profile.ssid) - 1] = '\0';
                profile.password[sizeof(profile.password) - 1] = '\0';
                profiles[i] = profile;
                if (profile.ssid[0]) {
                    Serial.printf("[WiFi] Loaded profile %u (%s), %s.\n",
                                  static_cast<unsigned>(i + 1), profile.ssid,
                                  profile.disabled ? "disabled" : "enabled");
                }
            }
        }
    }
    setDisconnected(WiFiState::NoTarget);
    if (hasEnabledProfiles()) {
        bootWaitStartedMs = millis();
        state = WiFiState::WaitingForBoot;
        Serial.printf("[WiFi] First automatic connection in %lu seconds.\n",
                      static_cast<unsigned long>(kBootConnectDelayMs / 1000U));
    }
}

void init()
{
    screen = Screen::Status;
    menuProfile = {};
    setupError = nullptr;
    menuCursor = 0;
    screenDirty = true;
    lastDrawMs = 0;
    encSnapshot = g.encRaw;
    Serial.println(F("[WiFi] Manage saved profiles with wifi list, wifi set 1|2, or wifi clear 1|2."));
}

void update()
{
    const int32_t delta = takeEncoderDelta(encSnapshot);
    const bool press = takeEncoderButton();
    const bool user = takeUserButton();
    if (screen == Screen::Password) {
        updatePassword(delta, press, user);
    } else if (screen != Screen::Status) {
        updateSetup(delta, press, user);
    } else {
        if (delta) {
            menuCursor = moveSelection(menuCursor, delta, sizeof(kMenuLabels) / sizeof(kMenuLabels[0]));
            screenDirty = true;
        }
        if (user || (press && menuCursor == 3)) {
            requestExitSubPage();
            return;
        }
        if (press) {
            setupError = nullptr;
            screenDirty = true;
            if (menuCursor == 0) {
                screen = Screen::Networks;
                networkCursor = 0;
                startScan();
            } else {
                screen = menuCursor == 1 ? Screen::Forget : Screen::ToggleProfile;
                saveSlot = 0;
            }
        }
    }
    pollSerial();
}

void tick()
{
    const uint32_t now = millis();
    if (state == WiFiState::WaitingForBoot && now - bootWaitStartedMs >= kBootConnectDelayMs) {
        state = WiFiState::NoTarget;
        reconnectRequested |= hasEnabledProfiles();
        screenDirty = true;
    }
    if (reconnectRequested && !scanInProgress) {
        reconnectRequested = false;
        WiFi.disconnect(false);
        connectSavedProfiles();
    }

    if (state == WiFiState::StartingStation && millis() - stationEnabledMs >= kConnectSettleMs) {
        beginConnectAttempt(0);
    }
    if (scanRequested && state != WiFiState::StartingStation && state != WiFiState::Connecting) {
        startScan();
    }
    if (scanInProgress && now - scanStartedMs >= kScanSettleMs) {
        const int result = scanStarted ? WiFi.scanComplete() : WiFi.scanNetworks(true);
        scanStarted = true;
        if (result != WIFI_SCAN_RUNNING) {
            scanInProgress = false;
            if (result < 0) {
                scanMessage = "WiFi scan failed";
                Serial.printf("[WiFi] Scan failed (%d).\n", result);
            } else {
                scanCount = result;
                collectNetworks();
                scanMessage = networks.empty() ? "No 2.4 GHz networks found" : nullptr;
                Serial.printf("[WiFi] Scan found %d APs, %u selectable networks.\n",
                              scanCount, static_cast<unsigned>(networks.size()));
            }
            screenDirty = true;
            WiFi.scanDelete();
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
            Serial.printf("[WiFi] Timed out connecting to %s (station status %d).\n",
                          targetSsid.c_str(), static_cast<int>(WiFi.status()));
            beginConnectAttempt(connectAttempt + 1U);
        }
    } else if (state == WiFiState::Connected) {
        if (WiFi.status() != WL_CONNECTED) {
            Serial.println(F("[WiFi] Connection lost. Reconnecting."));
            setDisconnected(WiFiState::NoTarget);
            reconnectRequested = hasEnabledProfiles();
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
    } else if (state == WiFiState::Failed && !scanInProgress && now - retryStartedMs >= kRetryMs) {
        Serial.println(F("[WiFi] Retrying saved profiles after restarting station mode."));
        WiFi.enableSTA(false);
        connectSavedProfiles();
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
