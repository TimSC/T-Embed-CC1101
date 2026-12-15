#pragma once

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <esp_mac.h>
#include <mqtt_client.h>
#include <mbedtls/x509_crt.h>
#include "time_sync.h"

namespace thermostat_mqtt {
enum class HeatSignal : uint8_t { Unknown, Off, On };

namespace {
constexpr char kPrefsKey[] = "thermoMqtt";
constexpr char kTlsKey[] = "mqttTls";
constexpr char kCaKey[] = "mqttCa";
constexpr size_t kMaxCaLength = 3500;
constexpr char kCaBegin[] = "-----BEGIN CERTIFICATE-----";
constexpr uint32_t kReadingCheckMs = 30000;
constexpr uint32_t kStartRetryMs = 5000;
constexpr uint32_t kRetireMs = 1500;

struct Settings {
    char uri[128];
    char prefix[64];
    char username[64];
    char password[64];
    uint8_t enabled;
};

struct ReadingPayload {
    char text[16]{};
};

struct PublishedState {
    uint32_t session = 0;
    uint32_t lastCheckMs = 0;
    ReadingPayload temperature;
    ReadingPayload humidity;
    uint16_t target = 0;
    HeatSignal heat = HeatSignal::Unknown;
    bool readingsSent = false;
    bool readingsAvailable = false;
    bool targetSent = false;
    bool heatSent = false;
};

Settings settings{};
Settings draft{};
PublishedState published;
esp_mqtt_client_handle_t client = nullptr;
std::atomic<bool> connected{false};
std::atomic<uint32_t> session{0};
std::atomic<int> publishedId{-1};
std::atomic<float> pendingTarget{-1.0f};
uint32_t lastStartMs = 0;
uint32_t retireStartedMs = 0;
int retireId = -1;
bool startFailed = false;
bool restart = false;
bool retiring = false;
bool tlsEnabled = false;
String brokerCa;
String activeBrokerCa;
String caInput;
char secureUri[sizeof(Settings::uri) + 1]{};
char defaultPrefix[32]{};
char deviceId[sizeof("ESP32_000000")]{};
char temperatureTopic[80]{};
char humidityTopic[80]{};
char availabilityTopic[80]{};
char heatTopic[80]{};
char targetTopic[80]{};
char targetCommandTopic[80]{};

enum class Input : uint8_t { Command, Uri, Prefix, Username, Password, Ca };
Input input = Input::Command;
char line[sizeof(Settings::uri)]{};
size_t lineLength = 0;
bool overflow = false;
bool skipLf = false;

const char* topicPrefix()
{
    return settings.prefix[0] ? settings.prefix : defaultPrefix;
}

void receiveTarget(const esp_mqtt_event_t& event)
{
    char payload[24];
    if (event.retain || event.current_data_offset != 0 || event.data_len != event.total_data_len ||
        event.data_len <= 0 || event.data_len >= static_cast<int>(sizeof(payload)) ||
        event.topic_len != static_cast<int>(strlen(targetCommandTopic)) ||
        memcmp(event.topic, targetCommandTopic, event.topic_len) != 0 ||
        memchr(event.data, '\0', event.data_len)) {
        return;
    }
    memcpy(payload, event.data, event.data_len);
    payload[event.data_len] = '\0';
    if (strspn(payload, "0123456789.+- \t\r\n") != static_cast<size_t>(event.data_len)) {
        return;
    }
    char* end = nullptr;
    const float value = std::strtof(payload, &end);
    if (end != payload && std::isfinite(value) && value >= 0.0f &&
        end[strspn(end, " \t\r\n")] == '\0') {
        pendingTarget = value;
    }
}

void onEvent(void*, esp_event_base_t, int32_t eventId, void* data)
{
    switch (eventId) {
        case MQTT_EVENT_CONNECTED:
            ++session;
            connected = true;
            if (esp_mqtt_client_subscribe(static_cast<esp_mqtt_event_handle_t>(data)->client,
                                          targetCommandTopic, 1) < 0) {
                Serial.println(F("[MQTT] Could not subscribe to target commands."));
            }
            Serial.println(F("[MQTT] Connected."));
            break;
        case MQTT_EVENT_DISCONNECTED:
            connected = false;
            pendingTarget = -1.0f;
            Serial.println(F("[MQTT] Disconnected."));
            break;
        case MQTT_EVENT_PUBLISHED:
            publishedId = static_cast<esp_mqtt_event_handle_t>(data)->msg_id;
            break;
        case MQTT_EVENT_DATA:
            receiveTarget(*static_cast<esp_mqtt_event_handle_t>(data));
            break;
        case MQTT_EVENT_ERROR: {
            const auto* error = static_cast<esp_mqtt_event_handle_t>(data)->error_handle;
            if (error && error->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT) {
                Serial.printf("[MQTT] Transport error 0x%x, TLS error %d, certificate flags 0x%x.\n",
                              static_cast<unsigned>(error->esp_tls_last_esp_err), error->esp_tls_stack_err,
                              static_cast<unsigned>(error->esp_tls_cert_verify_flags));
            } else if (error) {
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
    const int id = esp_mqtt_client_enqueue(client, topic, payload, 0, 1, true, true);
    if (id >= 0) {
        Serial.printf("[MQTT] Queued %s id=%d.\n", topic, id);
    } else {
        Serial.printf("[MQTT] Failed to queue %s (%d).\n", topic, id);
    }
    return id;
}

bool enqueueReading(const char* topic, const float value, ReadingPayload* previous = nullptr)
{
    ReadingPayload payload;
    snprintf(payload.text, sizeof(payload.text), "%.1f", value);
    if (previous && strcmp(previous->text, payload.text) == 0) {
        return true;
    }
    if (enqueue(topic, payload.text) < 0) {
        return false;
    }
    if (previous) {
        *previous = payload;
    }
    return true;
}

bool startClient()
{
    snprintf(temperatureTopic, sizeof(temperatureTopic), "%s/temperature", topicPrefix());
    snprintf(humidityTopic, sizeof(humidityTopic), "%s/humidity", topicPrefix());
    snprintf(availabilityTopic, sizeof(availabilityTopic), "%s/availability", topicPrefix());
    snprintf(heatTopic, sizeof(heatTopic), "%s/heating", topicPrefix());
    snprintf(targetTopic, sizeof(targetTopic), "%s/target", topicPrefix());
    snprintf(targetCommandTopic, sizeof(targetCommandTopic), "%s/target/set", topicPrefix());

    esp_mqtt_client_config_t config{};
    config.uri = settings.uri;
    if (tlsEnabled) {
        if (!activeBrokerCa.reserve(brokerCa.length())) {
            Serial.println(F("[MQTT] Could not allocate broker CA certificate."));
            return false;
        }
        activeBrokerCa = brokerCa;
        snprintf(secureUri, sizeof(secureUri), "mqtts://%s", settings.uri + sizeof("mqtt://") - 1);
        config.uri = secureUri;
        config.cert_pem = activeBrokerCa.c_str();
    }
    config.username = settings.username[0] ? settings.username : nullptr;
    config.password = settings.password[0] ? settings.password : nullptr;
    config.lwt_topic = availabilityTopic;
    config.lwt_msg = "offline";
    config.lwt_qos = 1;
    config.lwt_retain = 1;
    config.keepalive = 30;
    config.network_timeout_ms = tlsEnabled ? 4000 : 1500;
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
    activeBrokerCa = String();
    connected = false;
    pendingTarget = -1.0f;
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

const char* tlsWaitReason()
{
    if (!tlsEnabled) {
        return nullptr;
    }
    if (!brokerCa.length()) {
        return "SSL needs a CA certificate (USB)";
    }
    return time_sync::unixTime() ? nullptr : "SSL waiting for clock sync";
}

void handleCaLine(const char* text)
{
    if (!text[0]) {
        return;
    }
    const bool firstLine = !caInput.length();
    if (firstLine && strcmp(text, kCaBegin) != 0) {
        Serial.println(F("[MQTT] Paste the CA certificate in PEM format."));
        return;
    }
    if (caInput.length() + strlen(text) + 1 > kMaxCaLength || !caInput.concat(text) || !caInput.concat('\n')) {
        Serial.println(F("[MQTT] Certificate too large or out of memory. Use mqtt ca to try again."));
    } else if (firstLine) {
        Serial.println(F("[MQTT] PEM header received. Waiting for END CERTIFICATE."));
        return;
    } else if (strcmp(text, "-----END CERTIFICATE-----") != 0) {
        return;
    } else {
        mbedtls_x509_crt certificate;
        mbedtls_x509_crt_init(&certificate);
        const int parsed = mbedtls_x509_crt_parse(&certificate,
            reinterpret_cast<const unsigned char*>(caInput.c_str()), caInput.length() + 1);
        const bool isCa = parsed == 0 && certificate.ca_istrue;
        mbedtls_x509_crt_free(&certificate);
        if (!isCa) {
            Serial.println(F("[MQTT] Invalid CA certificate."));
        } else if (!gPrefsReady || gPrefs.putString(kCaKey, caInput) != caInput.length()) {
            Serial.println(F("[MQTT] Could not save CA certificate."));
        } else {
            brokerCa = std::move(caInput);
            restart = client != nullptr;
            startFailed = false;
            Serial.println(F("[MQTT] Saved broker CA certificate."));
        }
    }
    caInput = String();
    input = Input::Command;
}

void handleLine(const char* text)
{
    if (strcmp(text, "mqtt cancel") == 0) {
        input = Input::Command;
        draft = {};
        caInput = String();
        Serial.println(F("[MQTT] Setup cancelled."));
        return;
    }
    if (input == Input::Ca) {
        handleCaLine(text);
        return;
    }
    if (input == Input::Command) {
        if (strcmp(text, kCaBegin) == 0) {
            caInput = String();
            input = Input::Ca;
            handleCaLine(text);
        } else if (strcmp(text, "mqtt setup") == 0) {
            draft = {};
            input = Input::Uri;
            Serial.println(F("[MQTT] Enter broker URI (mqtt://host:1883), or mqtt cancel."));
        } else if (strcmp(text, "mqtt ca") == 0) {
            caInput = String();
            input = Input::Ca;
            Serial.println(F("[MQTT] Paste the broker CA PEM, including BEGIN/END CERTIFICATE lines."));
        } else if (text[0]) {
            Serial.println(F("[MQTT] Use mqtt setup for broker settings or mqtt ca for the SSL certificate."));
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
    uint8_t mac[6]{};
    if (esp_read_mac(mac, ESP_MAC_WIFI_STA) == ESP_OK) {
        // Match the bundled ESP-MQTT client's default ID, including letter case.
        snprintf(deviceId, sizeof(deviceId), "ESP32_%02x%02X%02X",
                 static_cast<unsigned>(mac[3]), static_cast<unsigned>(mac[4]), static_cast<unsigned>(mac[5]));
    }
    snprintf(defaultPrefix, sizeof(defaultPrefix), "thermostat/%012llx",
             static_cast<unsigned long long>(ESP.getEfuseMac()));
    if (gPrefsReady) {
        tlsEnabled = gPrefs.getBool(kTlsKey, false);
        brokerCa = gPrefs.getString(kCaKey, "");
    }
    if (gPrefsReady && gPrefs.getBytesLength(kPrefsKey) == sizeof(settings)) {
        gPrefs.getBytes(kPrefsKey, &settings, sizeof(settings));
        settings.uri[sizeof(settings.uri) - 1] = '\0';
        settings.prefix[sizeof(settings.prefix) - 1] = '\0';
        settings.username[sizeof(settings.username) - 1] = '\0';
        settings.password[sizeof(settings.password) - 1] = '\0';
    }
}

bool takeTargetCommand(float& target)
{
    if (!settings.enabled || restart || !connected || WiFi.status() != WL_CONNECTED) {
        return false;
    }
    target = pendingTarget.exchange(-1.0f);
    return target >= 0.0f;
}

void tick(const float temperature, const float humidity, const bool valid, const HeatSignal heat, const uint16_t target)
{
    const uint32_t now = millis();
    if (client && (retiring || restart || !settings.enabled)) {
        retireClient(now);
        return;
    }
    if (!settings.enabled || !settings.uri[0] || WiFi.status() != WL_CONNECTED || tlsWaitReason()) {
        return;
    }
    if (!client) {
        if (!startFailed || now - lastStartMs >= kStartRetryMs) {
            lastStartMs = now;
            startFailed = !startClient();
        }
        return;
    }
    if (!connected) {
        return;
    }
    const uint32_t currentSession = session.load();
    if (currentSession != published.session) {
        published = {};
        published.session = currentSession;
    }
    const bool targetDue = !published.targetSent || target != published.target;
    const bool heatDue = !published.heatSent || heat != published.heat;
    const bool availabilityDue = !published.readingsSent || valid != published.readingsAvailable;
    const bool readingsDue = availabilityDue || (valid && now - published.lastCheckMs >= kReadingCheckMs);
    if (!targetDue && !heatDue && !readingsDue) {
        return;
    }
    static uint32_t lastBlockedMs = 0;
    const int pending = esp_mqtt_client_get_outbox_size(client);
    if (pending != 0) {
        if (now - lastBlockedMs >= kReadingCheckMs) {
            Serial.printf("[MQTT] Publish waiting for outbox (%d bytes).\n", pending);
            lastBlockedMs = now;
        }
        return;
    }

    if (targetDue && enqueueReading(targetTopic, target / 10.0f)) {
        published.target = target;
        published.targetSent = true;
    }
    if (heatDue) {
        // Clear a previous boot's retained signal until this boot has sent one.
        const char* payload = heat == HeatSignal::On ? "ON" : heat == HeatSignal::Off ? "OFF" : "";
        if (enqueue(heatTopic, payload) >= 0) {
            published.heat = heat;
            published.heatSent = true;
        }
    }
    if (!readingsDue) {
        return;
    }
    if (valid && (!enqueueReading(temperatureTopic, temperature, &published.temperature) ||
                  !enqueueReading(humidityTopic, humidity, &published.humidity))) {
        return;
    }
    if (availabilityDue && enqueue(availabilityTopic, valid ? "online" : "offline") < 0) {
        return;
    }
    published.readingsSent = true;
    published.readingsAvailable = valid;
    published.lastCheckMs = now;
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
    if (const char* reason = tlsWaitReason()) {
        return reason;
    }
    if (connected && !restart) {
        return tlsEnabled ? "Connected (SSL)" : "Connected";
    }
    return startFailed ? "Retry pending" : "Connecting to broker";
}

bool toggle()
{
    Settings updated = settings;
    updated.enabled = !updated.enabled;
    return save(updated);
}

bool toggleTls()
{
    if (!gPrefsReady || gPrefs.putBool(kTlsKey, !tlsEnabled) == 0) {
        return false;
    }
    tlsEnabled = !tlsEnabled;
    restart = client != nullptr;
    startFailed = false;
    return true;
}

void resetInput()
{
    input = Input::Command;
    draft = {};
    caInput = String();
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
