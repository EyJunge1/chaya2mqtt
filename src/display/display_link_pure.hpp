#pragma once

#include "display_config.hpp"
#include "view_state.hpp"

#include <cstdint>

/** Pairing controls messaging, not the local counters or link indicator. */
constexpr auto displayShowsHeart(bool apMode, bool brokerConfigured) -> bool { return !apMode && brokerConfigured; }

/** Which Lucide heart glyph the STA heart screen should show. */
enum class DisplayHeartIcon : uint8_t {
    Filled = 0,
    Crack = 1,
};

/** Tracks continuous Wi-Fi/MQTT outage for the heart-crack grace period. */
struct DisplayLinkState {
    unsigned long outageSinceMs = 0UL;
    bool inOutage = false;
};

/** STA is "online" only when Wi-Fi and MQTT are both up. AP/setup ignores link health. */
inline auto displayLinkIsOnline(bool apMode, bool wifiOk, bool mqttOk) -> bool {
    if (apMode) {
        return true;
    }
    return wifiOk && mqttOk;
}

/**
 * Decide filled vs crack heart.
 * Starts the outage timer on the first unhealthy sample; switches to crack after
 * graceMs of continuous outage; returns to filled immediately when healthy again.
 * Millis wrap is handled via unsigned subtraction.
 */
inline auto displayHeartIconDecide(bool apMode, bool wifiOk, bool mqttOk, unsigned long nowMs, unsigned long graceMs,
                                   DisplayLinkState &st) -> DisplayHeartIcon {
    if (displayLinkIsOnline(apMode, wifiOk, mqttOk)) {
        st = {};
        return DisplayHeartIcon::Filled;
    }

    if (!st.inOutage) {
        st.inOutage = true;
        st.outageSinceMs = nowMs;
        return DisplayHeartIcon::Filled;
    }

    const unsigned long downFor = nowMs - st.outageSinceMs;
    if (downFor >= graceMs) {
        return DisplayHeartIcon::Crack;
    }
    return DisplayHeartIcon::Filled;
}

inline auto displayViewForHeartIcon(DisplayHeartIcon icon) -> DisplayView {
    return icon == DisplayHeartIcon::Crack ? DisplayView::HeartCrack : DisplayView::Heart;
}
