#pragma once

#include <LittleFS.h>
#include <SD.h>
#include <esp_partition.h>
#include <esp_timer.h>

namespace temperature_log {
struct Reading {
    uint32_t seconds;
    float temperature;
    float humidity;
};

namespace {
constexpr uint32_t kDaySeconds = 86400;
constexpr uint32_t kRetentionSeconds = 30 * kDaySeconds;
constexpr uint32_t kFlashIntervalSeconds = 600;
constexpr uint32_t kRamIntervalSeconds = 60;
constexpr uint32_t kRamRetentionSeconds = 3600;
constexpr char kDirectory[] = "/readings";
constexpr char kTempFile[] = "/readings/trim.tmp";

Reading recent[kRamRetentionSeconds / kRamIntervalSeconds]{};
size_t oldest = 0;
size_t recentCount = 0;
uint32_t nextRamSample = 0;
uint32_t lastFlashSlot = UINT32_MAX;
uint32_t lastPruneSlot = UINT32_MAX;
fs::FS* storage = nullptr;
bool flashMountAttempted = false;
bool flashMounted = false;
bool sdTestActive = false;
bool sdProbeDue = true;
uint32_t lastSdProbeMs = 0;
constexpr uint32_t kSdProbeIntervalMs = kFlashIntervalSeconds * 1000;

enum class Export : uint8_t { None, Recent, History };
Export exportMode = Export::None;
char command[24]{};
size_t commandLength = 0;
bool commandOverflow = false;
Reading exportRecent[sizeof(recent) / sizeof(recent[0])]{};
size_t exportRecentCount = 0;
size_t exportIndex = 0;
uint32_t exportDay = 0;
uint32_t exportLastDay = 0;
uint32_t exportCutoff = 0;
File exportFile;

void dailyPath(char (&path)[32], const uint32_t day)
{
    snprintf(path, sizeof(path), "%s/%lu.csv", kDirectory, static_cast<unsigned long>(day));
}

bool readRow(File& file, char (&row)[48])
{
    size_t length = 0;
    while (file.available()) {
        const int ch = file.read();
        if (ch == '\n') {
            row[length] = '\0';
            return length != 0 && length < sizeof(row) - 1;
        }
        if (ch < 0) {
            break;
        }
        if (length < sizeof(row) - 1) {
            row[length++] = ch;
        }
    }
    row[length] = '\0';
    return false;
}

bool parseRow(const char* row, Reading& reading)
{
    unsigned long seconds;
    float temperature, humidity;
    int length = 0;
    if (sscanf(row, "%lu,%f,%f%n", &seconds, &temperature, &humidity, &length) != 3 ||
        row[length] != '\0' || seconds == 0 || seconds > UINT32_MAX) {
        return false;
    }
    reading = {static_cast<uint32_t>(seconds), temperature, humidity};
    return true;
}

bool validRow(const char* row, uint32_t& timestamp)
{
    Reading reading{};
    if (!parseRow(row, reading)) {
        return false;
    }
    timestamp = reading.seconds;
    return true;
}

bool trimBoundaryDay(const uint32_t cutoff)
{
    char path[32];
    dailyPath(path, cutoff / kDaySeconds);
    File source = storage->open(path, FILE_READ);
    if (!source) {
        return !storage->exists(path);
    }
    char row[48];
    uint32_t timestamp;
    bool needsTrim = false;
    while (source.available()) {
        if (!readRow(source, row) || !validRow(row, timestamp) || timestamp < cutoff) {
            needsTrim = true;
            break;
        }
    }
    if (!needsTrim) {
        return true;
    }
    if (!source.seek(0)) {
        return false;
    }
    File kept = storage->open(kTempFile, FILE_WRITE);
    if (!kept) {
        return false;
    }
    while (source.available()) {
        if (readRow(source, row) && validRow(row, timestamp) && timestamp >= cutoff &&
            (kept.print(row) != strlen(row) || kept.write('\n') != 1)) {
            return false;
        }
    }
    source.close();
    const bool empty = kept.size() == 0;
    kept.close();
    if (empty) {
        storage->remove(kTempFile);
        return storage->remove(path);
    }
    if (storage != &SD) {
        return storage->rename(kTempFile, path);
    }
    // FAT cannot rename over an existing file. Keep the old copy until the new one is in place.
    char backup[32];
    snprintf(backup, sizeof(backup), "%s/%lu.bak", kDirectory,
             static_cast<unsigned long>(cutoff / kDaySeconds));
    if (!storage->rename(path, backup)) {
        return false;
    }
    if (!storage->rename(kTempFile, path)) {
        storage->rename(backup, path);
        return false;
    }
    return storage->remove(backup);
}

bool prune(const uint32_t cutoff)
{
    File dir = storage->open(kDirectory);
    if (!dir || !dir.isDirectory()) {
        return false;
    }
    bool ok = true;
    for (String path = dir.getNextFileName(); path.length(); path = dir.getNextFileName()) {
        unsigned long day;
        int length = 0;
        const char* name = strrchr(path.c_str(), '/');
        name = name ? name + 1 : path.c_str();
        if (sscanf(name, "%lu%n", &day, &length) != 1 || !length) {
            continue;
        }
        const bool backup = strcmp(name + length, ".bak") == 0;
        if (!backup && strcmp(name + length, ".csv") != 0) {
            continue;
        }
        char daily[32];
        dailyPath(daily, day);
        if (backup) {
            char backupPath[32];
            snprintf(backupPath, sizeof(backupPath), "%s/%lu.bak", kDirectory, day);
            if (day < cutoff / kDaySeconds || storage->exists(daily)) {
                ok = storage->remove(backupPath) && ok;
            } else {
                ok = storage->rename(backupPath, daily) && ok;
            }
        } else if (day < cutoff / kDaySeconds) {
            ok = storage->remove(daily) && ok;
        }
    }
    return ok && trimBoundaryDay(cutoff);
}

bool append(const uint32_t timestamp, const float temperature, const float humidity)
{
    char path[32];
    dailyPath(path, timestamp / kDaySeconds);
    File file = storage->open(path, "a+");
    if (!file) {
        return false;
    }
    // Resume cleanly if power was lost part way through writing the last row.
    const size_t size = file.size();
    if (size) {
        if (!file.seek(size - 1)) {
            return false;
        }
        const bool partial = file.read() != '\n';
        if (!file.seek(size) || (partial && file.write('\n') != 1)) {
            return false;
        }
    }
    char row[48];
    const int length = snprintf(row, sizeof(row), "%lu,%.2f,%.2f\n",
                                static_cast<unsigned long>(timestamp), temperature, humidity);
    return length > 0 && static_cast<size_t>(length) < sizeof(row) &&
           file.write(reinterpret_cast<const uint8_t*>(row), length) == static_cast<size_t>(length);
}

bool recordedSlot(const uint32_t timestamp)
{
    char path[32];
    dailyPath(path, timestamp / kDaySeconds);
    File file = storage->open(path, FILE_READ);
    char row[48];
    while (file && file.available()) {
        uint32_t saved;
        if (readRow(file, row) && validRow(row, saved) && saved / kFlashIntervalSeconds == timestamp / kFlashIntervalSeconds) {
            return true;
        }
    }
    return false;
}

void pollExport()
{
    if (exportMode == Export::None || Serial.availableForWrite() < 48) {
        return;
    }
    if (exportMode == Export::Recent && exportIndex < exportRecentCount) {
        const Reading& item = exportRecent[exportIndex++];
        Serial.printf("%lu,%.2f,%.2f\n", static_cast<unsigned long>(item.seconds), item.temperature, item.humidity);
        return;
    }
    if (exportMode == Export::History) {
        if (exportFile && exportFile.available()) {
            char row[48];
            uint32_t timestamp;
            if (readRow(exportFile, row) && validRow(row, timestamp) && timestamp >= exportCutoff) {
                Serial.println(row);
            }
            return;
        }
        exportFile.close();
        if (exportDay <= exportLastDay) {
            char path[32];
            dailyPath(path, exportDay++);
            exportFile = storage->open(path, FILE_READ);
            return;
        }
    }
    Serial.println(F("[Log] End."));
    exportMode = Export::None;
}

void startExport(const char* input)
{
    if (strcmp(input, "log cancel") == 0) {
        exportFile.close();
        exportMode = Export::None;
    } else if (strcmp(input, "log recent") == 0) {
        exportFile.close();
        exportMode = Export::Recent;
        exportIndex = 0;
        exportRecentCount = recentCount;
        for (size_t i = 0; i < recentCount; ++i) {
            exportRecent[i] = recent[(oldest + i) % (sizeof(recent) / sizeof(recent[0]))];
        }
        Serial.println(F("uptime_seconds,temperature_c,humidity_rh"));
    } else if (strcmp(input, "log history") == 0) {
        const uint32_t now = time_sync::unixTime();
        if (!storage || !now) {
            Serial.println(F("[Log] History requires storage and synchronized time."));
            return;
        }
        exportFile.close();
        exportMode = Export::History;
        exportCutoff = now - kRetentionSeconds;
        exportDay = exportCutoff / kDaySeconds;
        exportLastDay = now / kDaySeconds;
        Serial.println(F("unix_seconds_utc,temperature_c,humidity_rh"));
    }
}

bool partitionErased()
{
    const esp_partition_t* partition = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, "spiffs");
    if (!partition) {
        return false;
    }
    uint8_t block[1024];
    for (size_t offset = 0; offset < partition->size; offset += sizeof(block)) {
        const size_t length = min(sizeof(block), partition->size - offset);
        if (esp_partition_read(partition, offset, block, length) != ESP_OK) {
            return false;
        }
        for (size_t i = 0; i < length; ++i) {
            if (block[i] != 0xFF) {
                return false;
            }
        }
    }
    return true;
}

void useFlash()
{
    if (!flashMountAttempted) {
        flashMountAttempted = true;
        const bool opened = LittleFS.begin(false) || (partitionErased() && LittleFS.begin(true));
        flashMounted = opened && (LittleFS.exists(kDirectory) || LittleFS.mkdir(kDirectory));
    }
    if (flashMounted) {
        storage = &LittleFS;
        Serial.println(F("[Log] Using internal flash."));
    } else {
        storage = nullptr;
        Serial.println(F("[Log] No history storage available. RAM logging remains active."));
    }
}

void selectStorage(const uint32_t nowMs)
{
    if (storage == &SD || exportMode == Export::History ||
        (!sdProbeDue && nowMs - lastSdProbeMs < kSdProbeIntervalMs)) {
        return;
    }
    sdProbeDue = false;
    lastSdProbeMs = nowMs;
    board_spi_deselect_all();
    if (SD.begin(BOARD_SD_CS, gSubPageGfx.getSPIinstance(), 4000000) &&
        (SD.exists(kDirectory) || SD.mkdir(kDirectory))) {
        storage = &SD;
        lastPruneSlot = UINT32_MAX;
        Serial.println(F("[Log] Using SD card."));
    } else {
        SD.end();
        if (!storage && (!flashMountAttempted || flashMounted)) {
            useFlash();
        }
    }
}

bool updateHistory(const uint32_t now, const float temperature, const float humidity, const bool valid)
{
    const uint32_t slot = now / kFlashIntervalSeconds;
    if (slot != lastPruneSlot) {
        lastPruneSlot = slot;
        if (!prune(now - kRetentionSeconds)) {
            return false;
        }
    }
    if (valid && slot != lastFlashSlot) {
        if (!recordedSlot(now) && !append(now, temperature, humidity)) {
            return false;
        }
        lastFlashSlot = slot;
    }
    return true;
}
}  // namespace

struct HistoryReader {
    fs::FS* source = nullptr;
    uint32_t day = 0;
    uint32_t lastDay = 0;
    size_t offset = 0;
};

HistoryReader historyReader(const uint32_t start, const uint32_t end)
{
    HistoryReader reader;
    reader.source = storage;
    reader.day = start / kDaySeconds;
    reader.lastDay = end / kDaySeconds;
    return reader;
}

// Read a bounded batch so loading a graph does not hold up the control loop.
bool readHistoryBatch(HistoryReader& reader, void (*accept)(const Reading&))
{
    if (!reader.source || reader.source != storage || reader.day > reader.lastDay) {
        return false;
    }
    char path[32];
    dailyPath(path, reader.day);
    File file = reader.source->open(path, FILE_READ);
    if (file && file.seek(reader.offset)) {
        char row[48];
        Reading reading{};
        for (uint8_t i = 0; i < 48 && file.available(); ++i) {
            if (readRow(file, row) && parseRow(row, reading)) {
                accept(reading);
            }
        }
        if (file.available()) {
            reader.offset = file.position();
            return true;
        }
    }
    reader.offset = 0;
    return ++reader.day <= reader.lastDay;
}

void readRecent(void (*accept)(const Reading&))
{
    constexpr size_t capacity = sizeof(recent) / sizeof(recent[0]);
    for (size_t i = 0; i < recentCount; ++i) {
        accept(recent[(oldest + i) % capacity]);
    }
}

void tick(const float temperature, const float humidity, const bool valid)
{
    const uint32_t uptime = esp_timer_get_time() / 1000000;
    constexpr size_t capacity = sizeof(recent) / sizeof(recent[0]);
    while (recentCount && uptime - recent[oldest].seconds >= kRamRetentionSeconds) {
        oldest = (oldest + 1) % capacity;
        --recentCount;
    }
    if (valid && uptime >= nextRamSample) {
        recent[(oldest + recentCount) % capacity] = {uptime, temperature, humidity};
        ++recentCount;
        nextRamSample = uptime + kRamIntervalSeconds;
    }

    if (g.activePage == PageId::SD) {
        // The diagnostic owns the card and may unmount it between tests.
        if (!sdTestActive) {
            sdTestActive = true;
            if (storage == &SD) {
                storage = nullptr;
            }
        }
        return;
    }
    if (sdTestActive) {
        sdTestActive = false;
        sdProbeDue = true;
    }

    const uint32_t now = time_sync::unixTime();
    if (!now) {
        return;
    }
    selectStorage(millis());
    if (!storage) {
        return;
    }
    if (!updateHistory(now, temperature, humidity, valid)) {
        if (storage == &SD) {
            Serial.println(F("[Log] SD history write failed; falling back to flash."));
            exportFile.close();
            if (exportMode == Export::History) {
                exportMode = Export::None;
            }
            SD.end();
            lastSdProbeMs = millis();
            lastPruneSlot = UINT32_MAX;
            useFlash();
            if (!storage || updateHistory(now, temperature, humidity, valid)) {
                return;
            }
        }
        lastFlashSlot = now / kFlashIntervalSeconds;
        Serial.println(F("[Log] Could not update flash history."));
    }
}

void pollSerial()
{
    // This runs only on the Time page, where other USB command handlers are inactive.
    for (uint8_t i = 0; i < sizeof(command) && Serial.available(); ++i) {
        const int ch = Serial.read();
        if (ch == '\n' || ch == '\r') {
            if (commandLength && !commandOverflow) {
                command[commandLength] = '\0';
                startExport(command);
            }
            commandLength = 0;
            commandOverflow = false;
        } else if (ch >= 32) {
            if (commandLength < sizeof(command) - 1) {
                command[commandLength++] = ch;
            } else {
                commandOverflow = true;
            }
        }
    }
    pollExport();
}

void stopExport()
{
    exportFile.close();
    exportMode = Export::None;
    commandLength = 0;
    commandOverflow = false;
}
}  // namespace temperature_log
