#pragma once

#include "thermostat_mqtt.h"

namespace mqtt_settings_ui {
namespace {
enum Row : uint8_t { Publishing, Broker, Prefix, Username, Password, Back };
constexpr uint32_t kHoldMs = 2000;

char edit[sizeof(thermostat_mqtt::Settings::uri)]{};
size_t position = 0;
size_t limit = 0;
const char* alphabet = nullptr;
const char* error = nullptr;
Row row = Publishing;
bool editing = false;

struct ButtonPress {
    bool pending = false;

    enum Action : uint8_t { None, Short, Long };

    Action update(const Btn& button, const bool pressed)
    {
        pending |= pressed;
        if (!pending || (button.pressed && millis() - button.lastChangeMs < kHoldMs)) {
            return None;
        }
        pending = false;
        return button.pressed ? Long : Short;
    }
};

ButtonPress boot;
ButtonPress user;

const char* fieldLabel()
{
    switch (row) {
        case Broker: return "Broker address";
        case Prefix: return "Topic prefix";
        case Username: return "Username";
        default: return "Password";
    }
}

const char* brokerAddress()
{
    const char* uri = thermostat_mqtt::settings.uri;
    return strncmp(uri, "mqtt://", 7) == 0 ? uri + 7 : uri;
}

void startEdit()
{
    const auto& settings = thermostat_mqtt::settings;
    const char* value;
    switch (row) {
        case Broker:
            value = brokerAddress();
            limit = sizeof(settings.uri) - sizeof("mqtt://");
            alphabet = "0123456789.:abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-[]";
            break;
        case Prefix:
            value = settings.prefix;
            limit = sizeof(settings.prefix) - 1;
            alphabet = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/_-";
            break;
        case Username:
            value = settings.username;
            limit = sizeof(settings.username) - 1;
            alphabet = kRotaryTextChars;
            break;
        default:
            value = settings.password;
            limit = sizeof(settings.password) - 1;
            alphabet = kRotaryTextChars;
            break;
    }
    snprintf(edit, limit + 1, "%s", value);
    position = 0;
    boot = {};
    user = {};
    editing = true;
}

bool saveEdit()
{
    auto updated = thermostat_mqtt::settings;
    switch (row) {
        case Broker:
            snprintf(updated.uri, sizeof(updated.uri), "mqtt://%.*s",
                     static_cast<int>(sizeof(updated.uri) - sizeof("mqtt://")), edit);
            if (!thermostat_mqtt::validUri(updated.uri)) {
                error = "Enter a host or IP, optionally followed by :port";
                return false;
            }
            break;
        case Prefix:
            if (!thermostat_mqtt::validPrefix(edit)) {
                error = "Use a prefix without leading or trailing slashes";
                return false;
            }
            strcpy(updated.prefix, edit);
            break;
        case Username:
            strcpy(updated.username, edit);
            break;
        case Password:
            strcpy(updated.password, edit);
            break;
        default:
            return false;
    }
    if (!thermostat_mqtt::save(updated)) {
        error = "Could not save MQTT settings";
        return false;
    }
    return true;
}

void finishEdit()
{
    memset(edit, 0, sizeof(edit));
    editing = false;
}

bool updateEditor(const int32_t delta, const bool press, const bool back)
{
    const auto bootAction = boot.update(g.encBtn, press);
    const auto userAction = user.update(g.usrBtn, back);
    if (!delta && bootAction == ButtonPress::None && userAction == ButtonPress::None) {
        return false;
    }
    error = nullptr;
    if (delta) {
        const int32_t count = strlen(alphabet);
        const char* found = edit[position] ? strchr(alphabet, edit[position]) : nullptr;
        const int32_t index = found ? found - alphabet : (delta > 0 ? count - 1 : 0);
        edit[position] = alphabet[(index + delta % count + count) % count];
    }
    if (bootAction == ButtonPress::Long && saveEdit()) {
        finishEdit();
    } else if (bootAction == ButtonPress::Short && edit[position] && position + 1 < limit) {
        ++position;
    } else if (userAction == ButtonPress::Long) {
        memset(edit + position, 0, sizeof(edit) - position);
    } else if (userAction == ButtonPress::Short) {
        if (position > 0) {
            --position;
        } else {
            finishEdit();
        }
    }
    return true;
}

void drawEditor()
{
    drawPageHeader(fieldLabel());
    gSubPageGfx.setTextColor(kUiMuted, kUiBg);
    const char* hint = row == Broker ? "Host or IP[:port] (default port 1883)" :
        row == Prefix ? "Leave empty for the device prefix" : "Leave empty when no login is required";
    gSubPageGfx.drawString(hint, 10, 32, 1);
    constexpr size_t columns = 24;
    constexpr size_t pageSize = 3 * columns;
    const size_t first = position / pageSize * pageSize;
    const size_t length = strlen(edit);
    for (size_t i = first; i < first + pageSize && (i < length || i <= position); ++i) {
        const size_t cell = i - first;
        const int16_t x = 10 + (cell % columns) * 12;
        const int16_t y = 48 + (cell / columns) * 21;
        const bool focused = i == position;
        const char glyph[] = {row == Password && !focused ? '*' : edit[i], '\0'};
        gSubPageGfx.setTextColor(focused ? TFT_CYAN : TFT_WHITE, kUiBg);
        gSubPageGfx.drawString(glyph, x, y, 2);
        if (focused) {
            gSubPageGfx.drawFastHLine(x, y + 16, 10, TFT_CYAN);
        }
    }
    gSubPageGfx.setTextColor(error ? TFT_ORANGE : kUiMuted, kUiBg);
    gSubPageGfx.drawString(error ? error : "HOLD BOOT=save  HOLD USER=erase from cursor", 10, 131, 1);
    drawPageFooter(position ? "TURN=char  BOOT=next  USER=prev" : "TURN=char  BOOT=next  USER=cancel");
}

void drawSetting(const Row item, const int16_t y, const char* label, const char* value)
{
    const bool selected = item == row;
    const uint16_t bg = selected ? TFT_CYAN : kUiCard;
    gSubPageGfx.fillRoundRect(8, y, gSubPageGfx.width() - 16, 17, 4, bg);
    gSubPageGfx.setTextColor(selected ? TFT_BLACK : TFT_WHITE, bg);
    gSubPageGfx.drawString(label, 14, y + 5, 1);
    const String text(value);
    gSubPageGfx.drawString(text.length() > 31 ? text.substring(0, 28) + "..." : text, 114, y + 5, 1);
}
}  // namespace

void init()
{
    row = Publishing;
    error = nullptr;
    finishEdit();
}

void deinit()
{
    finishEdit();
    thermostat_mqtt::resetInput();
}

bool update(const int32_t delta, const bool press, const bool back, bool& dirty)
{
    if (editing) {
        dirty |= updateEditor(delta, press, back);
        return false;
    }
    if (delta) {
        constexpr int32_t count = Back + 1;
        row = static_cast<Row>((row + delta % count + count) % count);
        error = nullptr;
        dirty = true;
    }
    if (back || (press && row == Back)) {
        deinit();
        return true;
    }
    if (press) {
        error = nullptr;
        if (row == Publishing) {
            if (!thermostat_mqtt::toggle()) {
                error = "Could not save MQTT settings";
            }
        } else {
            thermostat_mqtt::resetInput();
            startEdit();
        }
        dirty = true;
    }
    if (!editing && thermostat_mqtt::pollSerial()) {
        dirty = true;
    }
    return false;
}

void draw()
{
    if (editing) {
        drawEditor();
        return;
    }
    const auto& settings = thermostat_mqtt::settings;
    drawPageHeader("MQTT Settings");
    drawSetting(Publishing, 27, "Publishing", settings.enabled ? "Enabled" : "Disabled");
    drawSetting(Broker, 47, "Broker", settings.uri[0] ? brokerAddress() : "Not configured");
    drawSetting(Prefix, 67, "Topic prefix", thermostat_mqtt::topicPrefix());
    drawSetting(Username, 87, "Username", settings.username[0] ? settings.username : "None");
    drawSetting(Password, 107, "Password", settings.password[0] ? "Set" : "None");
    gSubPageGfx.setTextColor(error ? TFT_ORANGE : TFT_CYAN, kUiBg);
    gSubPageGfx.drawString(error ? error : thermostat_mqtt::status(), 10, 131, 2);
    drawPageFooter("TURN=select  BOOT=edit  USER=back", row == Back);
}
}  // namespace mqtt_settings_ui
