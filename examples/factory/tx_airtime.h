#pragma once

#include <cstdint>
#include <cstring>

class TxAirtime {
public:
    bool fits(uint32_t nowMs, uint8_t percent, uint32_t requiredMs)
    {
        advance(nowMs);
        return percent == 0 || totalMs_ + requiredMs <= kWindowMs * percent / 100;
    }

    void record(uint32_t nowMs, uint32_t airtimeMs)
    {
        advance(nowMs);
        buckets_[current_] += airtimeMs;
        totalMs_ += airtimeMs;
    }

private:
    static constexpr uint32_t kWindowMs = 300000;
    static constexpr uint32_t kBucketMs = 1000;
    // Retain the oldest partial bucket in full so we never round airtime down.
    static constexpr uint16_t kBucketCount = kWindowMs / kBucketMs + 1;
    uint32_t buckets_[kBucketCount] = {};
    uint32_t totalMs_ = 0;
    uint32_t bucketStartMs_ = 0;
    uint16_t current_ = 0;

    void advance(uint32_t nowMs)
    {
        const uint32_t steps = (nowMs - bucketStartMs_) / kBucketMs;
        bucketStartMs_ += steps * kBucketMs;
        if (steps >= kBucketCount) {
            std::memset(buckets_, 0, sizeof(buckets_));
            current_ = 0;
            totalMs_ = 0;
            return;
        }
        for (uint32_t i = 0; i < steps; ++i) {
            current_ = (current_ + 1) % kBucketCount;
            totalMs_ -= buckets_[current_];
            buckets_[current_] = 0;
        }
    }
};
