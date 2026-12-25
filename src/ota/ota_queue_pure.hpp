#pragma once

#include "ota.hpp"

inline void otaApplyChannel(OtaStatus &status, bool &havePendingRelease, OtaChannel channel) {
    if (status.channel == channel) {
        return;
    }
    status.channel = channel;
    havePendingRelease = false;
    status.availableVersion[0] = '\0';
    if (status.phase == OtaPhase::Available || status.phase == OtaPhase::Error) {
        status.phase = OtaPhase::Idle;
        status.error[0] = '\0';
    }
}

/** runGithubCheck may replace the copied release only when no install is queued. */
inline auto otaGithubCheckMayClearPendingRelease(bool installQueued) -> bool { return !installQueued; }
