#pragma once

#include <atomic>
#include <mqtt_client.h>

namespace thermostat_mqtt {
namespace {
constexpr char kPrefsKey[] = "thermoMqtt";
constexpr uint32_t kPublishMs = 30000;
constexpr uint32_t kStartRetryMs = 5000;
constexpr uint32_t kRetireMs = 1500;

struct Settings {
    char uri[128];
    char prefix[64];
    char username[64];
    char password[64];
    uint8_t enabled;
};

Settings settings{};
Settings draft{};
esp_mqtt_client_handle_t client = nullptr;
std::atomic<bool> connected{false};
std::atomic<uint32_t> session{0};
std::atomic<int> publishedId{-1};
uint32_t publishedSession = 0;
uint32_t lastPublishedMs = 0;
uint32_t lastStartMs = 0;
uint32_t retireStartedMs = 0;
int retireId = -1;
bool startFailed = false;
bool restart = false;
bool readingsAvailable = false;
bool retiring = false;
char defaultPrefix[32]{};
char temperatureTopic[80]{};
char humidityTopic[80]{};
char availabilityTopic[80]{};

enum class Input : uint8_t { Command, Uri, Prefix, Username, Password };
Input input = Input::Command;
char line[sizeof(Settings::uri)]{};
size_t lineLength = 0;
bool overflow = false;
bool skipLf = false;

const char* topicPrefix()
{
    return settings.prefix[0] ? settings.prefix : defaultPrefix;
}

void onEvent(void*, esp_event_base_t, int32_t eventId, void* data)
{
    switch (eventId) {
        case MQTT_EVENT_CONNECTED:
            ++session;
            connected = true;
            Serial.println(F("[MQTT] Connected."));
            break;
        case MQTT_EVENT_DISCONNECTED:
            connected = false;
            Serial.println(F("[MQTT] Disconnected."));
            break;
        case MQTT_EVENT_PUBLISHED:
            publishedId = static_cast<esp_mqtt_event_handle_t>(data)->msg_id;
            break;
        case MQTT_EVENT_ERROR: {
            const auto* error = static_cast<esp_mqtt_event_handle_t>(data)->error_handle;
            if (error) {
                Serial.printf("[MQTT] Error type %d, broker return code %d.\n",
                              static_cast<int>(error->error_type), static_cast<int>(error->connect_return_code));
            }
            break;
        }
        default:
            break;
    }
}

int enqueue(const char* topic, const char* payload)
{
    return esp_mqtt_client_enqueue(client, topic, payload, 0, 1, true, true);
}

bool startClient()
{
    snprintf(temperatureTopic, sizeof(temperatureTopic), "%s/temperature", topicPrefix());
    snprintf(humidityTopic, sizeof(humidityTopic), "%s/humidity", topicPrefix());
    snprintf(availabilityTopic, sizeof(availabilityTopic), "%s/availability", topicPrefix());

    esp_mqtt_client_config_t config{};
    config.uri = settings.uri;
    config.username = settings.username[0] ? settings.username : nullptr;
    config.password = settings.password[0] ? settings.password : nullptr;
    config.lwt_topic = availabilityTopic;
    config.lwt_msg = "offline";
    config.lwt_qos = 1;
    config.lwt_retain = 1;
    config.keepalive = 30;
    config.network_timeout_ms = 1500;
    config.reconnect_timeout_ms = 5000;

    client = esp_mqtt_client_init(&config);
    if (client && esp_mqtt_client_register_event(client, MQTT_EVENT_ANY, onEvent, nullptr) == ESP_OK &&
        esp_mqtt_client_start(client) == ESP_OK) {
        return true;
    }
    if (client) {
        esp_mqtt_client_destroy(client);
        client = nullptr;
    }
    Serial.println(F("[MQTT] Could not start client."));
    return false;
}

void retireClient(const uint32_t now)
{
    if (!retiring) {
        publishedId = -1;
        retireId = connected ? enqueue(availabilityTopic, "offline") : -1;
        retireStartedMs = now;
        retiring = true;
    }
    if (retireId >= 0 && connected && publishedId != retireId && now - retireStartedMs < kRetireMs) {
        return;
    }
    esp_mqtt_client_destroy(client);
    client = nullptr;
    connected = false;
    retiring = false;
    restart = false;
    startFailed = false;
}

bool save(const Settings& updated)
{
    if (!gPrefsReady || gPrefs.putBytes(kPrefsKey, &updated, sizeof(updated)) != sizeof(updated)) {
        return false;
    }
    settings = updated;
    restart = client != nullptr;
    startFailed = false;
    return true;
}

bool validUri(const char* uri)
{
    return strncmp(uri, "mqtt://", 7) == 0 && uri[7] &&
           strpbrk(uri + 7, " @/?#\t") == nullptr;
}

bool validPrefix(const char* prefix)
{
    if (!prefix[0]) {
        return true;
    }
    const size_t length = strlen(prefix);
    return prefix[0] != '/' && prefix[length - 1] != '/' && !strstr(prefix, "//") &&
           strspn(prefix, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/_-") == length;
}

void handleLine(const char* text)
{
    if (strcmp(text, "mqtt cancel") == 0) {
        input = Input::Command;
        draft = {};
        Serial.println(F("[MQTT] Setup cancelled."));
        return;
    }
    if (input == Input::Command) {
        if (strcmp(text, "mqtt setup") == 0) {
            draft = {};
            input = Input::Uri;
            Serial.println(F("[MQTT] Enter broker URI (mqtt://host:1883), or mqtt cancel."));
        } else if (text[0]) {
            Serial.println(F("[MQTT] Use mqtt setup to configure the broker."));
        }
    } else if (input == Input::Uri) {
        if (!validUri(text)) {
            Serial.println(F("[MQTT] Enter mqtt://host or mqtt://host:port without credentials."));
            return;
        }
        strcpy(draft.uri, text);
        input = Input::Prefix;
        Serial.printf("[MQTT] Enter topic prefix, or leave blank for %s.\n", defaultPrefix);
    } else if (input == Input::Prefix) {
        if (strlen(text) >= sizeof(draft.prefix) || !validPrefix(text)) {
            Serial.println(F("[MQTT] Enter a prefix of up to 63 letters, digits, slashes, underscores or hyphens."));
            return;
        }
        strcpy(draft.prefix, text);
        input = Input::Username;
        Serial.println(F("[MQTT] Enter username, or leave blank."));
    } else if (input == Input::Username) {
        if (strlen(text) >= sizeof(draft.username)) {
            Serial.println(F("[MQTT] Username too long (maximum 63 bytes)."));
            return;
        }
        strcpy(draft.username, text);
        input = Input::Password;
        Serial.println(F("[MQTT] Enter password, or leave blank."));
    } else {
        if (strlen(text) >= sizeof(draft.password)) {
            Serial.println(F("[MQTT] Password too long (maximum 63 bytes)."));
            return;
        }
        strcpy(draft.password, text);
        draft.enabled = settings.enabled;
        if (save(draft)) {
            Serial.printf("[MQTT] Saved. Topics use %s/.\n", topicPrefix());
        } else {
            Serial.println(F("[MQTT] Could not save configuration."));
        }
        input = Input::Command;
        draft = {};
    }
}
}  // namespace

void begin()
{
    snprintf(defaultPrefix, sizeof(defaultPrefix), "thermostat/%012llx",
             static_cast<unsigned long long>(ESP.getEfuseMac()));
    if (gPrefsReady && gPrefs.getBytesLength(kPrefsKey) == sizeof(settings)) {
        gPrefs.getBytes(kPrefsKey, &settings, sizeof(settings));
        settings.uri[sizeof(settings.uri) - 1] = '\0';
        settings.prefix[sizeof(settings.prefix) - 1] = '\0';
        settings.username[sizeof(settings.username) - 1] = '\0';
        settings.password[sizeof(settings.password) - 1] = '\0';
    }
}

void tick(const float temperature, const float humidity, const bool valid)
{
    const uint32_t now = millis();
    if (client && (retiring || restart || !settings.enabled)) {
        retireClient(now);
        return;
    }
    if (!settings.enabled || !settings.uri[0] || WiFi.status() != WL_CONNECTED) {
        return;
    }
    if (!client) {
        if (!startFailed || now - lastStartMs >= kStartRetryMs) {
            lastStartMs = now;
            startFailed = !startClient();
        }
        return;
    }
    const uint32_t currentSession = session.load();
    if (!connected || esp_mqtt_client_get_outbox_size(client) != 0) {
        return;
    }
    const bool newSession = currentSession != publishedSession;
    if (!newSession && valid == readingsAvailable && (!valid || now - lastPublishedMs < kPublishMs)) {
        return;
    }

    if (valid) {
        char value[16];
        snprintf(value, sizeof(value), "%.1f", temperature);
        if (enqueue(temperatureTopic, value) < 0) {
            return;
        }
        snprintf(value, sizeof(value), "%.1f", humidity);
        if (enqueue(humidityTopic, value) < 0) {
            return;
        }
    }
    if ((newSession || valid != readingsAvailable) &&
        enqueue(availabilityTopic, valid ? "online" : "offline") < 0) {
        return;
    }
    publishedSession = currentSession;
    readingsAvailable = valid;
    lastPublishedMs = now;
}

const char* status()
{
    if (!settings.enabled) {
        return "Disabled";
    }
    if (!settings.uri[0]) {
        return "Broker not configured";
    }
    if (WiFi.status() != WL_CONNECTED) {
        return "Waiting for WiFi";
    }
    if (connected && !restart) {
        return "Connected";
    }
    return startFailed ? "Retry pending" : "Connecting to broker";
}

bool toggle()
{
    Settings updated = settings;
    updated.enabled = !updated.enabled;
    return save(updated);
}

void resetInput()
{
    input = Input::Command;
    draft = {};
    memset(line, 0, sizeof(line));
    lineLength = 0;
    overflow = false;
    skipLf = false;
}

bool pollSerial()
{
    bool received = false;
    for (size_t i = 0; i < sizeof(line) && Serial.available(); ++i) {
        const int ch = Serial.read();
        if (ch < 0) {
            break;
        }
        if (ch == '\n' && skipLf) {
            skipLf = false;
            continue;
        }
        skipLf = ch == '\r';
        if (ch == '\r' || ch == '\n') {
            if (overflow) {
                Serial.println(F("[MQTT] Input too long. Re-enter this line."));
            } else {
                line[lineLength] = '\0';
                handleLine(line);
            }
            memset(line, 0, sizeof(line));
            lineLength = 0;
            overflow = false;
            received = true;
        } else if (lineLength == sizeof(line) - 1) {
            overflow = true;
        } else if (ch >= 32) {
            line[lineLength++] = static_cast<char>(ch);
        }
    }
    return received;
}
}  // namespace thermostat_mqtt
