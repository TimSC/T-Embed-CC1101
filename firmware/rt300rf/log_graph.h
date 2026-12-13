#pragma once

#include "temperature_log.h"

namespace log_graph {
namespace {
struct Duration {
    uint32_t seconds;
    const char* label;
};

constexpr Duration kDurations[] = {
    {3600, "1 hour"}, {6 * 3600, "6 hours"}, {86400, "24 hours"},
    {7 * 86400, "7 days"}, {30 * 86400, "30 days"},
};
constexpr int32_t kDurationCount = sizeof(kDurations) / sizeof(kDurations[0]);
constexpr int16_t kColumns = 320;

struct PlotPoint {
    uint32_t seconds;
    float value;
};

PlotPoint points[kColumns]{};
temperature_log::HistoryReader reader;
uint8_t range = 0;
int16_t width = 0;
uint32_t endTime = 0;
uint32_t maxGap = 0;
float minimum = 0;
float maximum = 0;
bool hasData = false;
bool loading = false;
bool humidity = false;

void addReading(const temperature_log::Reading& reading)
{
    const uint32_t duration = kDurations[range].seconds;
    if (reading.seconds > endTime || endTime - reading.seconds > duration) {
        return;
    }
    const float value = humidity ? reading.humidity : reading.temperature;
    if (!std::isfinite(value)) {
        return;
    }
    const uint32_t age = endTime - reading.seconds;
    const int16_t column = (duration - age) * (width - 1) / duration;
    if (!hasData) {
        minimum = maximum = value;
        hasData = true;
    } else {
        minimum = min(minimum, value);
        maximum = max(maximum, value);
    }
    // Keep the newest sample for each horizontal pixel. Store age plus one so uptime zero is valid.
    const uint32_t position = duration - age + 1;
    if (position >= points[column].seconds) {
        points[column] = {position, value};
    }
}

void loadRecent()
{
    endTime = esp_timer_get_time() / 1000000;
    maxGap = 3 * 60;
    temperature_log::readRecent(addReading);
}

void load()
{
    memset(points, 0, sizeof(points));
    hasData = false;
    const uint32_t duration = kDurations[range].seconds;
    endTime = time_sync::unixTime();
    reader = temperature_log::historyReader(endTime > duration ? endTime - duration : 0, endTime);
    loading = endTime != 0 && reader.source;
    if (loading) {
        maxGap = 3 * 600;
    } else {
        loadRecent();
    }
}
}  // namespace

void begin(const bool showHumidity)
{
    humidity = showHumidity;
    range = 0;
    width = min<int16_t>(kColumns, gSubPageGfx.width());
    load();
}

void changeRange(const int32_t delta)
{
    range = (range + delta % kDurationCount + kDurationCount) % kDurationCount;
    load();
}

bool tick()
{
    if (!loading || temperature_log::readHistoryBatch(reader, addReading)) {
        return false;
    }
    loading = false;
    if (!hasData) {
        loadRecent();
    }
    return true;
}

void draw(float (*displayTemperature)(float), const char* temperatureUnit)
{
    const int16_t height = gSubPageGfx.height();
    const int16_t top = kHeaderH;
    const int16_t bottom = height - kFooterH - 1;
    drawPageHeader("");
    drawPageFooter("", false, false);
    gSubPageGfx.setTextDatum(TL_DATUM);
    gSubPageGfx.setTextColor(TFT_WHITE, TFT_NAVY);
    gSubPageGfx.drawCentreString(kDurations[range].label, width / 2, 5, 2);
    if (loading || !hasData) {
        gSubPageGfx.setTextColor(TFT_WHITE, kUiBg);
        gSubPageGfx.drawCentreString(loading ? "Loading..." : "No readings", width / 2, height / 2, 2);
        return;
    }

    char label[18];
    snprintf(label, sizeof(label), "%.1f%s%s", humidity ? maximum : displayTemperature(maximum),
             humidity ? "" : " ", humidity ? "%" : temperatureUnit);
    gSubPageGfx.drawString(label, kMargin, 7, 1);
    snprintf(label, sizeof(label), "%.1f%s%s", humidity ? minimum : displayTemperature(minimum),
             humidity ? "" : " ", humidity ? "%" : temperatureUnit);
    gSubPageGfx.setTextColor(TFT_WHITE, TFT_DARKGREY);
    gSubPageGfx.drawString(label, kMargin, height - kFooterH + 4, 1);

    const uint16_t color = humidity ? TFT_CYAN : TFT_ORANGE;
    const float span = maximum - minimum;
    const uint32_t columnSeconds = kDurations[range].seconds / width;
    int16_t prevX = -1;
    int16_t prevY = 0;
    for (int16_t x = 0; x < width; ++x) {
        if (!points[x].seconds) {
            continue;
        }
        const int16_t y = span > 0 ? bottom - lroundf((points[x].value - minimum) * (bottom - top) / span)
                                   : (top + bottom) / 2;
        if (prevX >= 0 && points[x].seconds - points[prevX].seconds <= maxGap + columnSeconds) {
            gSubPageGfx.drawLine(prevX, prevY, x, y, color);
        } else {
            gSubPageGfx.drawFastHLine(x, y, 1, color);
        }
        prevX = x;
        prevY = y;
    }
}
}  // namespace log_graph
