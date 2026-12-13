#pragma once

namespace salus_tx {
constexpr uint8_t kThermostatOpenJumpers = 0U;  // 11111: all jumpers connected.

namespace {
constexpr uint8_t kJumperCount = 5;
// Frame layout documented in SalusRT300RF.md: a 24-bit 0xAAAAAA preamble, then
// the payload MSB first as 2D D4 <addr> <heat> <addr|heat> 5A.
constexpr uint8_t kSalusIdByte0 = 0x2D;
constexpr uint8_t kSalusIdByte1 = 0xD4;
constexpr uint8_t kSalusTailByte = 0x5A;
constexpr uint8_t kSalusHeatOn = 0x01;
constexpr uint8_t kSalusHeatOff = 0x02;
constexpr uint8_t kSalusPayloadBytes = 6;

constexpr float kTxFreqMHz = 868.286f;
constexpr float kTxBaudKbps = 2.4f;
constexpr float kTxDevKHz = 20.0f;

// An open jumper sets a bit in the third payload byte: jumper 1 open gives
// 0x80 down to jumper 5 open giving 0x08 (SalusRT300RF.md jumper table).
uint8_t salusAddressByte(const uint8_t openMask)
{
    uint8_t addr = 0;
    for (uint8_t i = 0; i < kJumperCount; ++i) {
        if (openMask & (1U << i)) {
            addr |= 1U << (kJumperCount + 2 - i);
        }
    }
    return addr;
}

void buildSalusPayload(const uint8_t openMask, const bool on,
                       uint8_t (&payload)[kSalusPayloadBytes])
{
    const uint8_t addr = salusAddressByte(openMask);
    const uint8_t heat = on ? kSalusHeatOn : kSalusHeatOff;
    payload[0] = kSalusIdByte0;
    payload[1] = kSalusIdByte1;
    payload[2] = addr;
    payload[3] = heat;
    payload[4] = addr | heat;
    payload[5] = kSalusTailByte;
}

}  // namespace

bool hasHeatAirtime()
{
    return page_cc1101::reserveAirtime(kTxFreqMHz,
        page_cc1101::kSalusTxRepeats * page_cc1101::reservePacketMs(kSalusPayloadBytes + 1, kTxBaudKbps));
}

page_cc1101::TxResult sendThermostatHeatRequest(const bool on, const uint8_t openMask,
                                               const bool cancelHeat)
{
    uint8_t payload[kSalusPayloadBytes];
    buildSalusPayload(openMask, on, payload);
    uint8_t airBytes[kSalusPayloadBytes + 1] = {0xAA};
    memcpy(airBytes + 1, payload, sizeof(payload));
    return page_cc1101::sendSalusFrame(airBytes, sizeof(airBytes), kTxFreqMHz, kTxBaudKbps,
                                      kTxDevKHz, cancelHeat);
}
}  // namespace salus_tx
