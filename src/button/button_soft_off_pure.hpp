#pragma once

#include "button_config.hpp"

/**
 * EXT1 ANY_LOW is level-triggered. Arm only when PWR is not already LOW
 * (Arduino digitalRead / rtc_gpio_get_level: LOW = 0).
 */
inline auto softOffMayArmExt1Wake(int pwrLevel) -> bool { return pwrLevel != 0; }

/** Continuous HIGH timer for the pre-EXT1 bounce settle. */
struct SoftOffReleaseSettle {
    unsigned long highSinceMs = 0;
    bool trackingHigh = false;
};

/** True once `pwrLevel` has been inactive (not LOW) for `settleMs`. Resets on LOW. */
inline auto softOffReleaseSettled(SoftOffReleaseSettle &st, int pwrLevel, unsigned long nowMs, unsigned long settleMs) -> bool {
    if (!softOffMayArmExt1Wake(pwrLevel)) {
        st = {};
        return false;
    }
    if (!st.trackingHigh) {
        st.trackingHigh = true;
        st.highSinceMs = nowMs;
        return false;
    }
    return nowMs - st.highSinceMs >= settleMs;
}

// A timeout only ends the pre-shutdown wait. It never authorizes EXT1.
enum class SoftOffRelease : uint8_t { Waiting, Settled, TimedOut };

inline auto softOffCheckRelease(SoftOffReleaseSettle &st, int level, unsigned long nowMs, unsigned long startedMs)
    -> SoftOffRelease {
    if (softOffReleaseSettled(st, level, nowMs, kSoftOffReleaseSettleMs)) {
        return SoftOffRelease::Settled;
    }
    return nowMs - startedMs >= kSoftOffReleaseTimeoutMs ? SoftOffRelease::TimedOut : SoftOffRelease::Waiting;
}
