#pragma once

#include <atomic>
#include <ctime>
#include <esp_sntp.h>

namespace time_sync {
constexpr size_t kServerCapacity = 96;

namespace {
constexpr char kEnabledKey[] = "ntpEnabled";
constexpr char kZoneKey[] = "clockZone";
constexpr uint32_t kWifiSettleMs = 10000;
constexpr const char* kServerKeys[] = {"ntpPrimary", "ntpFallback"};
char servers[2][kServerCapacity] = {"pool.ntp.org", "time.cloudflare.com"};
char activeServers[2][kServerCapacity]{};

struct Zone {
    const char* name;
    const char* rule;
};

constexpr Zone kZones[] = {
    {"UK / Ireland", "GMT0BST,M3.5.0/1,M10.5.0/2"},
    {"UTC", "UTC0"},
    {"Central Europe", "CET-1CEST,M3.5.0/2,M10.5.0/3"},
    {"US Eastern", "EST5EDT,M3.2.0/2,M11.1.0/2"},
    {"US Central", "CST6CDT,M3.2.0/2,M11.1.0/2"},
    {"US Mountain", "MST7MDT,M3.2.0/2,M11.1.0/2"},
    {"US Pacific", "PST8PDT,M3.2.0/2,M11.1.0/2"},
    {"India", "IST-5:30"},
    {"Japan", "JST-9"},
};
constexpr size_t kZoneCount = sizeof(kZones) / sizeof(kZones[0]);

bool enabled = true;
uint8_t zone = 0;
bool running = false;
bool resyncRequested = false;
bool wifiWasConnected = false;
uint32_t wifiConnectedMs = 0;
std::atomic<bool> synchronized{false};
std::atomic<bool> awaitingSync{false};

void applyZone()
{
    setenv("TZ", kZones[zone].rule, 1);
    tzset();
}

void onSync(struct timeval*)
{
    synchronized = true;
    awaitingSync = false;
}

bool validServer(const char* value)
{
    const char* label = value;
    for (const char* p = value; ; ++p) {
        const char c = *p;
        if (c == '.' || c == '\0') {
            if (p == label || p - label > 63 || *label == '-' || p[-1] == '-') {
                return false;
            }
            if (!c || !p[1]) {
                return true;
            }
            label = p + 1;
        } else if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') ||
                     (c >= 'A' && c <= 'Z') || c == '-')) {
            return false;
        }
    }
}
}  // namespace

void begin()
{
    if (gPrefsReady) {
        enabled = gPrefs.getBool(kEnabledKey, true);
        const uint8_t saved = gPrefs.getUChar(kZoneKey, 0);
        zone = saved < kZoneCount ? saved : 0;
        for (uint8_t i = 0; i < 2; ++i) {
            char stored[kServerCapacity]{};
            if (gPrefs.getBytesLength(kServerKeys[i]) == sizeof(stored) &&
                gPrefs.getBytes(kServerKeys[i], stored, sizeof(stored)) == sizeof(stored)) {
                stored[sizeof(stored) - 1] = '\0';
                if ((i == 1 && !stored[0]) || validServer(stored)) {
                    memcpy(servers[i], stored, sizeof(stored));
                }
            }
        }
    }
    applyZone();
    sntp_set_time_sync_notification_cb(onSync);
}

void tick()
{
    const bool wifiConnected = WiFi.status() == WL_CONNECTED;
    const uint32_t now = millis();
    if (wifiConnected && !wifiWasConnected) {
        wifiConnectedMs = now;
    }
    wifiWasConnected = wifiConnected;
    if (!enabled || !wifiConnected) {
        if (running) {
            esp_sntp_stop();
            running = false;
        }
        return;
    }
    if (now - wifiConnectedMs < kWifiSettleMs) {
        return;
    }
    if (!running || resyncRequested) {
        awaitingSync = true;
        if (running) {
            esp_sntp_stop();
        }
        // SNTP keeps pointers to the names while it is running.
        memcpy(activeServers, servers, sizeof(servers));
        configTzTime(kZones[zone].rule, activeServers[0], activeServers[1][0] ? activeServers[1] : nullptr);
        running = true;
        resyncRequested = false;
    }
}

const char* server(const bool fallback)
{
    return servers[fallback];
}

const char* saveServer(const bool fallback, const char* value)
{
    if (strlen(value) >= kServerCapacity || (!(fallback && !value[0]) && !validServer(value))) {
        return "Enter a hostname or IPv4 address";
    }
    if (strcmp(server(fallback), value) == 0) {
        return nullptr;
    }
    char stored[kServerCapacity]{};
    strcpy(stored, value);
    if (!gPrefsReady || gPrefs.putBytes(kServerKeys[fallback], stored, sizeof(stored)) != sizeof(stored)) {
        return "Could not save NTP server";
    }
    memcpy(servers[fallback], stored, sizeof(stored));
    resyncRequested = true;
    return nullptr;
}

bool toggle()
{
    if (!gPrefsReady || gPrefs.putBool(kEnabledKey, !enabled) == 0) {
        return false;
    }
    enabled = !enabled;
    return true;
}

bool nextZone()
{
    const uint8_t next = (zone + 1) % kZoneCount;
    if (!gPrefsReady || gPrefs.putUChar(kZoneKey, next) == 0) {
        return false;
    }
    zone = next;
    applyZone();
    return true;
}

bool requestSync()
{
    if (!enabled) {
        return false;
    }
    resyncRequested = true;
    return true;
}

const char* zoneName()
{
    return kZones[zone].name;
}

bool isEnabled()
{
    return enabled;
}

uint32_t unixTime()
{
    if (!synchronized) {
        return 0;
    }
    const time_t now = time(nullptr);
    return now >= 946684800 && static_cast<uint64_t>(now) <= UINT32_MAX ? static_cast<uint32_t>(now) : 0;
}

const char* status()
{
    if (!enabled) {
        return "WiFi time sync disabled";
    }
    if (WiFi.status() != WL_CONNECTED) {
        return synchronized ? "WiFi offline; clock running" : "Waiting for WiFi";
    }
    if (!wifiWasConnected || millis() - wifiConnectedMs < kWifiSettleMs) {
        return "Sync starts 10s after WiFi";
    }
    return awaitingSync || !synchronized ? "Waiting for time sync" : "Clock synchronized";
}

bool formatLocalTime(char* text, const size_t capacity)
{
    if (!synchronized) {
        return false;
    }
    const time_t now = time(nullptr);
    struct tm local{};
    return localtime_r(&now, &local) && strftime(text, capacity, "%a %d %b %Y  %H:%M:%S %Z", &local) != 0;
}
}  // namespace time_sync
