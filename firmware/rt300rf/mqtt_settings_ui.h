#pragma once

#include "thermostat_mqtt.h"
#include "rotary_text_editor.h"

namespace mqtt_settings_ui {
namespace {
enum Row : uint8_t { Publishing, Broker, Ssl, Prefix, Username, Password, Back, DeviceId };
RotaryTextEditor editor;
const char* error = nullptr;
Row row = Publishing;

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
    size_t limit;
    const char* alphabet;
    switch (row) {
        case Broker:
            value = brokerAddress();
            limit = sizeof(settings.uri) - sizeof("mqtt://");
            alphabet = "0123456789.:abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-[] ";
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
    editor.start(value, limit, alphabet);
}

const char* saveEdit(const char* edit)
{
    auto updated = thermostat_mqtt::settings;
    switch (row) {
        case Broker: {
            size_t length = strlen(edit);
            while (length > 0 && strchr(" \t\r\n\v\f", edit[length - 1])) {
                --length;
            }
            snprintf(updated.uri, sizeof(updated.uri), "mqtt://%.*s", static_cast<int>(length), edit);
            if (!thermostat_mqtt::validUri(updated.uri)) {
                return "Enter a host or IP, optionally followed by :port";
            }
            break;
        }
        case Prefix:
            if (!thermostat_mqtt::validPrefix(edit)) {
                return "Use a prefix without leading or trailing slashes";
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
            return "Select an MQTT setting";
    }
    return thermostat_mqtt::save(updated) ? nullptr : "Could not save MQTT settings";
}

void drawSetting(const Row item, const int16_t y, const char* label, const char* value)
{
    const bool selected = item == row;
    const uint16_t bg = selected ? TFT_CYAN : kUiCard;
    gSubPageGfx.fillRoundRect(8, y, gSubPageGfx.width() - 16, 14, 4, bg);
    gSubPageGfx.setTextColor(selected ? TFT_BLACK : TFT_WHITE, bg);
    gSubPageGfx.drawString(label, 14, y + 3, 1);
    const String text(value);
    gSubPageGfx.drawString(text.length() > 31 ? text.substring(0, 28) + "..." : text, 114, y + 3, 1);
}
}  // namespace

void init()
{
    row = Publishing;
    error = nullptr;
    editor.finish();
}

void deinit()
{
    editor.finish();
    thermostat_mqtt::resetInput();
}

bool update(const int32_t delta, const bool press, const bool back, bool& dirty)
{
    if (editor.active()) {
        dirty |= editor.update(delta, press, back, saveEdit);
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
        } else if (row == Ssl) {
            if (!thermostat_mqtt::toggleTls()) {
                error = "Could not save SSL setting";
            }
        } else {
            thermostat_mqtt::resetInput();
            startEdit();
        }
        dirty = true;
    }
    if (!editor.active() && thermostat_mqtt::pollSerial()) {
        dirty = true;
    }
    return false;
}

void draw()
{
    if (editor.active()) {
        const char* hint = row == Broker ?
            (thermostat_mqtt::tlsEnabled ? "Host[:port] (SSL default 8883)" : "Host or IP[:port] (default port 1883)") :
            row == Prefix ? "Leave empty for the device prefix" : "Leave empty when no login is required";
        editor.draw(fieldLabel(), hint, row == Password);
        return;
    }
    const auto& settings = thermostat_mqtt::settings;
    drawPageHeader("MQTT Settings");
    drawSetting(Publishing, 27, "Publishing", settings.enabled ? "Enabled" : "Disabled");
    drawSetting(Broker, 42, "Broker", settings.uri[0] ? brokerAddress() : "Not configured");
    drawSetting(Ssl, 57, "SSL", thermostat_mqtt::tlsEnabled ? "Enabled" : "Disabled");
    drawSetting(Prefix, 72, "Topic prefix", thermostat_mqtt::topicPrefix());
    drawSetting(Username, 87, "Username", settings.username[0] ? settings.username : "None");
    drawSetting(Password, 102, "Password", settings.password[0] ? "Set" : "None");
    const char* deviceId = thermostat_mqtt::deviceId;
    drawSetting(DeviceId, 117, "Device ID", deviceId[0] ? deviceId : "Unavailable");
    gSubPageGfx.setTextColor(error ? TFT_ORANGE : TFT_CYAN, kUiBg);
    gSubPageGfx.drawString(error ? error : thermostat_mqtt::status(), 10, 135, 2);
    drawPageFooter("TURN=select  BOOT=edit  USER=back", row == Back);
}
}  // namespace mqtt_settings_ui
