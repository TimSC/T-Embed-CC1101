#pragma once

namespace sht41 {

constexpr uint8_t kAddress = 0x44;
constexpr uint8_t kMeasureHighPrecision = 0xFD;
constexpr uint32_t kMeasurementDelayMs = 10;

inline uint8_t crc8(const uint8_t* data)
{
    // SHT41 appends a CRC-8 with polynomial 0x31 to each two-byte value.
    uint8_t crc = 0xFF;
    for (size_t byte = 0; byte < 2; ++byte) {
        crc ^= data[byte];
        for (uint8_t bit = 0; bit < 8; ++bit) {
            const bool highBit = (crc & 0x80) != 0;
            crc <<= 1;
            if (highBit) {
                crc ^= 0x31;
            }
        }
    }
    return crc;
}

inline const char* readMeasurement(float& temperatureC, float& humidityRh)
{
    Wire.beginTransmission(kAddress);
    Wire.write(kMeasureHighPrecision);
    const uint8_t status = Wire.endTransmission();
    if (status == 2) {
        return "SHT41 not detected at 0x44";
    }
    if (status != 0) {
        return "I2C write failed";
    }

    delay(kMeasurementDelayMs);
    uint8_t data[6];
    if (Wire.requestFrom(kAddress, sizeof(data), true) != sizeof(data)) {
        return "Incomplete sensor reply";
    }
    for (uint8_t& byte : data) {
        byte = static_cast<uint8_t>(Wire.read());
    }
    if (crc8(data) != data[2] || crc8(data + 3) != data[5]) {
        return "Sensor CRC check failed";
    }

    const uint16_t rawTemperature = (static_cast<uint16_t>(data[0]) << 8) | data[1];
    const uint16_t rawHumidity = (static_cast<uint16_t>(data[3]) << 8) | data[4];
    temperatureC = -45.0f + 175.0f * rawTemperature / 65535.0f;
    humidityRh = constrain(-6.0f + 125.0f * rawHumidity / 65535.0f, 0.0f, 100.0f);
    return nullptr;
}

}  // namespace sht41
