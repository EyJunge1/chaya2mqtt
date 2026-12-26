#pragma once

#include "wlan_config.hpp"

#include <algorithm>
#include <cstdint>

enum class WlanForceReassocResult : uint8_t { Begun = 0, SkippedConnected = 1, Deferred = 2, SoftAttempted = 3 };

/**
 * Pure Soft→Force decision: after @p softAttemptsBeforeForce soft reconnects,
 * escalate to forced reassociation (TEST-01 / STAB recovery).
 */
inline auto wlanSoftReconnectShouldForce(uint32_t failCount, uint32_t softAttemptsBeforeForce) -> bool {
    return failCount >= softAttemptsBeforeForce;
}

/** True when force was deferred — restore pending / undo cooldown. */
inline auto wlanForceCallerShouldUndo(WlanForceReassocResult result) -> bool {
    return result == WlanForceReassocResult::Deferred;
}

/** Increment fail-count only when force actually began (RC-NET-10). */
inline auto wlanForceCallerShouldCountFail(WlanForceReassocResult result) -> bool {
    return result == WlanForceReassocResult::Begun;
}

inline auto wlanReconnectDeadline(unsigned long now, uint32_t fails) -> unsigned long {
    const uint32_t shift = std::min(fails, static_cast<uint32_t>(6));
    const unsigned long backoff = std::min(kWifiReconnectBaseBackoffMs * (1UL << shift), kWifiReconnectMaxBackoffMs);
    const unsigned long deadline = now + backoff;
    return deadline == 0UL ? 1UL : deadline;
}
