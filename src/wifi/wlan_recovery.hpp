#pragma once

#include <cstdint>

/** After continuous STA link-down, force disconnect+begin (beyond SDK reconnect). */
constexpr unsigned long kWlanRecoveryLinkDownGraceMs = 45000UL;
/** Minimum spacing between forced reassociations. */
constexpr unsigned long kWlanRecoveryReassocCooldownMs = 30000UL;
/** Continuous link-down before controlled restart (OTA-blocked). */
constexpr unsigned long kWlanRecoveryRestartAfterMs = 600000UL;
/** Do not restart shortly after boot (flash/config storms). */
constexpr unsigned long kWlanRecoveryMinUptimeBeforeRestartMs = 900000UL;
/** Cap controlled recovery restarts per rolling day (STAB-03). */
constexpr uint8_t kWlanRecoveryMaxRestartsPerDay = 3U;

enum class WlanRecoveryAction : uint8_t {
    None = 0,
    ForcedReassoc = 1,
    Restart = 2,
};

struct WlanRecoveryState {
    unsigned long linkDownSinceMs = 0UL;
    unsigned long lastForcedReassocMs = 0UL;
};

/**
 * Pure recovery decision for unit tests.
 * Tracks continuous STA-down time; never reboots during OTA or without credentials.
 * @param restartsUsedToday when at/above max, prefer ForcedReassoc over Restart.
 */
inline auto wlanRecoveryDecide(bool apMode, bool staConnectedOk, bool otaBlocking, bool hasStaCredentials, unsigned long nowMs,
                               unsigned long uptimeMs, WlanRecoveryState &st, uint8_t restartsUsedToday = 0,
                               uint8_t maxRestartsPerDay = kWlanRecoveryMaxRestartsPerDay) -> WlanRecoveryAction {
    if (apMode || !hasStaCredentials) {
        st.linkDownSinceMs = 0UL;
        return WlanRecoveryAction::None;
    }
    if (staConnectedOk) {
        st.linkDownSinceMs = 0UL;
        return WlanRecoveryAction::None;
    }

    if (st.linkDownSinceMs == 0UL) {
        st.linkDownSinceMs = (nowMs == 0UL) ? 1UL : nowMs;
        return WlanRecoveryAction::None;
    }

    // Still track outage duration during OTA, but never touch the radio/reboot.
    if (otaBlocking) {
        return WlanRecoveryAction::None;
    }

    const unsigned long downFor = nowMs - st.linkDownSinceMs;

    if (uptimeMs >= kWlanRecoveryMinUptimeBeforeRestartMs && downFor >= kWlanRecoveryRestartAfterMs) {
        if (restartsUsedToday < maxRestartsPerDay) {
            return WlanRecoveryAction::Restart;
        }
        // Cap hit: keep trying ForcedReassoc instead of reboot storms (STAB-03).
        if (st.lastForcedReassocMs == 0UL || (nowMs - st.lastForcedReassocMs) >= kWlanRecoveryReassocCooldownMs) {
            st.lastForcedReassocMs = (nowMs == 0UL) ? 1UL : nowMs;
            return WlanRecoveryAction::ForcedReassoc;
        }
        return WlanRecoveryAction::None;
    }

    if (downFor >= kWlanRecoveryLinkDownGraceMs) {
        if (st.lastForcedReassocMs == 0UL || (nowMs - st.lastForcedReassocMs) >= kWlanRecoveryReassocCooldownMs) {
            st.lastForcedReassocMs = (nowMs == 0UL) ? 1UL : nowMs;
            return WlanRecoveryAction::ForcedReassoc;
        }
    }

    return WlanRecoveryAction::None;
}

/** Without a synced date we cannot charge a restart to the daily budget. */
inline auto recoveryRestartsUsed(uint32_t day, uint32_t storedDay, uint8_t storedCount) -> uint8_t {
    if (day == 0U) {
        return kWlanRecoveryMaxRestartsPerDay;
    }
    return day == storedDay ? storedCount : 0U;
}

struct RecoveryRestartNote {
    uint32_t day = 0U;
    uint8_t n = 0U;
};

/**
 * Next rec_day/rec_rst after a claimed recovery restart.
 * day==0 (clock not synced) → no persist (caller must skip the write).
 * New day starts at 1; same day increments (cap 255).
 */
inline auto recoveryNextRestartNote(uint32_t day, uint32_t storedDay, uint8_t storedN) -> RecoveryRestartNote {
    RecoveryRestartNote note{};
    if (day == 0U) {
        return note;
    }
    uint8_t n = (storedDay == day) ? storedN : 0U;
    if (n < 255U) {
        ++n;
    }
    note.day = day;
    note.n = n;
    return note;
}

inline auto recoveryPackNote(RecoveryRestartNote note) -> uint64_t { return (static_cast<uint64_t>(note.day) << 8U) | note.n; }

inline auto recoveryUnpackNote(uint64_t packed) -> RecoveryRestartNote {
    return {static_cast<uint32_t>(packed >> 8U), static_cast<uint8_t>(packed)};
}

// Network task only. A failed reservation takes the same reassociation path as a full budget.
struct RecoveryBudgetCache {
    uint32_t day = 0;
    uint8_t used = 0;
    unsigned long checkedAt = 0;

    [[nodiscard]] auto needsRead(uint32_t today, unsigned long now) const -> bool {
        return today != 0U && (today != day || now - checkedAt >= 300000UL);
    }

    template <typename Save> auto reserve(RecoveryRestartNote stored, Save save) -> bool {
        used = kWlanRecoveryMaxRestartsPerDay;
        if (recoveryRestartsUsed(day, stored.day, stored.n) >= kWlanRecoveryMaxRestartsPerDay) {
            return false;
        }
        const auto note = recoveryNextRestartNote(day, stored.day, stored.n);
        if (!save(recoveryPackNote(note))) {
            return false;
        }
        used = note.n;
        return true;
    }
};
