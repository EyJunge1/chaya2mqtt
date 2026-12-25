#pragma once

#include "battery_config.hpp"

#include <cstdint>
#include <iterator>
#include <span>

/** Average divider-side ADC mV samples; skip zeros (ADC read failure). Empty/all-zero → 0. */
inline auto batteryPackMilliVoltsFromAdcSamples(std::span<const int> samples, int dividerRatio) -> int {
    int sum = 0;
    int count = 0;
    for (const int sample : samples) {
        if (sample > 0) {
            sum += sample;
            ++count;
        }
    }
    if (count == 0) {
        return 0;
    }
    return (sum / count) * dividerRatio;
}

/** Piecewise-linear LiPo estimate from pack millivolts (0–100). */
inline auto batteryPctFromMilliVolts(int mv) -> int {
    struct Point {
        int mv;
        int pct;
    };
    static constexpr Point kCurve[] = {
        {3300, 0}, {3500, 5}, {3600, 10}, {3700, 20}, {3800, 35}, {3900, 55}, {4000, 75}, {4100, 90}, {4200, 100},
    };
    if (mv <= kCurve[0].mv) {
        return 0;
    }
    constexpr auto kLast = static_cast<int>(std::size(kCurve) - 1U);
    if (mv >= kCurve[kLast].mv) {
        return 100;
    }
    for (int i = 0; i < kLast; ++i) {
        if (mv <= kCurve[i + 1].mv) {
            const int span = kCurve[i + 1].mv - kCurve[i].mv;
            const int rise = kCurve[i + 1].pct - kCurve[i].pct;
            const int d = mv - kCurve[i].mv;
            return kCurve[i].pct + (span > 0 ? (rise * d) / span : 0);
        }
    }
    return 100;
}

/** Bridge one missed poll; failed reads never extend the original deadline. */
struct BatteryCache {
    int mv{};
    int64_t lastGoodMs{};

    void record(int measuredMv, int64_t nowMs) {
        if (measuredMv > 0) {
            mv = measuredMv;
            lastGoodMs = nowMs;
        }
    }

    [[nodiscard]] auto availableMv(int64_t nowMs) const -> int {
        return nowMs - lastGoodMs < 2 * static_cast<int64_t>(kBatteryPollMs) ? mv : 0;
    }
};

inline auto batteryCriticalLow(int pct) -> bool { return pct < kBatteryCriticalPct; }
