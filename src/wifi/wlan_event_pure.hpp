#pragma once

#include <cstdint>

/**
 * After pending.exchange(true): enqueue a NetCmd only on the false→true edge.
 * Already-true means a command is in-flight or wlanLoop will drain the flag.
 */
inline auto wlanNetCmdShouldEnqueue(bool previousPending) -> bool { return !previousPending; }

/**
 * Wrap-safe deadline within the caller's maximum cooldown.
 * nextAllowedMs == 0 means no deadline (due now).
 */
inline auto wlanMsBeforeDeadline(unsigned long nowMs, unsigned long nextAllowedMs, uint32_t maxDelayMs = INT32_MAX) -> bool {
    // An expired deadline left idle for more than half a millis cycle can look future-dated.
    const auto remaining = static_cast<uint32_t>(nextAllowedMs - nowMs);
    return nextAllowedMs != 0UL && remaining != 0U && remaining <= maxDelayMs;
}

/** Kick stays queued while a connection test or OTA owns the radio (BUG-NET-04). */
inline auto wifiScanServiceShouldDeferKick(bool connectionTestOwnsRadio, bool otaBusy) -> bool {
    return connectionTestOwnsRadio || otaBusy;
}

/** Do not consume the kick (or start a second sweep) while a scan is already running. */
inline auto wifiScanServiceMayStartKick(bool inProgress) -> bool { return !inProgress; }

/** Consume mDNS restart only when STA is up and the EPD window is idle (RC-NET-12 / RC-NET-14). */
inline auto wlanMdnsKickShouldConsume(bool epdActive, bool apMode, bool staOk) -> bool { return !epdActive && !apMode && staOk; }
