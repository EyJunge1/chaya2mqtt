#pragma once

#include "async/event_types.hpp"

#include <atomic>
#include <climits>
#include <cstdint>

// Only explicit view requests supersede a splash, not an ordinary counter update.
struct DisplayViewIntent {
    std::atomic<DisplayMsg::Cmd> latest{DisplayMsg::Cmd::DrawSplash};

    [[nodiscard]] auto splashCurrent() const -> bool { return latest.load() == DisplayMsg::Cmd::DrawSplash; }
};

// Owned by the display task. Preparation can fail before the waveform timer starts.
struct DisplayHeartRetry {
    unsigned long failedAt = 0;
    unsigned long delayMs = 0;

    void failed(unsigned long now) {
        failedAt = now;
        delayMs = delayMs == 0 ? 1000UL : (delayMs >= 30000UL ? 60000UL : delayMs * 2UL);
    }

    [[nodiscard]] auto remaining(unsigned long now) const -> unsigned long {
        const unsigned long elapsed = now - failedAt;
        return elapsed >= delayMs ? 0UL : delayMs - elapsed;
    }
};

/** Min interval between heart redraw enqueues (leading edge). */
constexpr unsigned long kHeartRedrawMinIntervalMs = 20000UL;

enum class DisplayHeartRedrawDecision : uint8_t {
    SkipUnchanged = 0,
    QueueNow = 1,
    DeferPending = 2,
};

/**
 * Decide whether a heart redraw should queue now, wait for the min interval
 * (trailing edge), or skip because raw counters, shown deltas, heart icon,
 * battery icon, and E-Ink dark mode already match the last painted frame.
 *
 * Shown deltas default to 0/0 so older call sites stay raw-only. After a
 * baseline roll the raw values match but shown drops (999+ → 0) — that must
 * QueueNow / DeferPending, not SkipUnchanged.
 */
inline auto displayHeartRedrawDecide(int currentRx, int currentTx, int lastDrawnRx, int lastDrawnTx, bool iconChanged,
                                     bool batteryIconChanged, unsigned long nowMs, unsigned long lastEnqueueMs,
                                     unsigned long minIntervalMs, int currentShownRx = 0, int currentShownTx = 0,
                                     int lastDrawnShownRx = 0, int lastDrawnShownTx = 0, bool einkDarkChanged = false)
    -> DisplayHeartRedrawDecision {
    if (currentRx == lastDrawnRx && currentTx == lastDrawnTx && currentShownRx == lastDrawnShownRx &&
        currentShownTx == lastDrawnShownTx && !iconChanged && !batteryIconChanged && !einkDarkChanged) {
        return DisplayHeartRedrawDecision::SkipUnchanged;
    }
    if (lastEnqueueMs != 0UL && (nowMs - lastEnqueueMs) < minIntervalMs) {
        return DisplayHeartRedrawDecision::DeferPending;
    }
    return DisplayHeartRedrawDecision::QueueNow;
}

/** SkipUnchanged must drop a deferred pending flag (BUG-UI-02). */
inline auto displayHeartSkipClearsPending(DisplayHeartRedrawDecision decision) -> bool {
    return decision == DisplayHeartRedrawDecision::SkipUnchanged;
}

template <typename Decide>
inline auto displayHeartResolvePending(std::atomic<bool> &pending, Decide decide) -> DisplayHeartRedrawDecision {
    const auto first = decide();
    if (!displayHeartSkipClearsPending(first)) {
        return first;
    }
    // Acquire earlier producers' updates before resampling. A later defer must
    // survive even if it arrives just after the final counter read.
    (void)pending.exchange(false, std::memory_order_acq_rel);
    return decide();
}

/** ULONG_MAX means no pending work. */
inline auto displayHeartRedrawWaitMs(unsigned long nowMs, unsigned long lastEnqueueMs, unsigned long minIntervalMs, bool pending,
                                     unsigned long retryMs = 0UL) -> unsigned long {
    if (!pending) {
        return ULONG_MAX;
    }
    const unsigned long elapsed = nowMs - lastEnqueueMs;
    const unsigned long intervalMs = lastEnqueueMs == 0UL || elapsed >= minIntervalMs ? 0UL : minIntervalMs - elapsed;
    return intervalMs > retryMs ? intervalMs : retryMs;
}

/** True when a follow-up redraw is needed after a completed heart paint. */
inline auto displayHeartNeedsFollowUpRedraw(int drawnRx, int drawnTx, int currentRx, int currentTx, bool iconChanged,
                                            bool batteryIconChanged, bool hadPending, int drawnShownRx = 0, int drawnShownTx = 0,
                                            int currentShownRx = 0, int currentShownTx = 0, bool einkDarkChanged = false)
    -> bool {
    return hadPending || iconChanged || batteryIconChanged || einkDarkChanged || currentRx != drawnRx || currentTx != drawnTx ||
           currentShownRx != drawnShownRx || currentShownTx != drawnShownTx;
}
