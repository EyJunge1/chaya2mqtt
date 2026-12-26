#pragma once

#include "ota.hpp"

#include <cstring>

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

/** Do not offer the previous channel's release as an install retry after a failed switch. */
inline void otaChannelSaveFailed(OtaStatus &status, bool &havePendingRelease) {
    havePendingRelease = false;
    status.availableVersion[0] = '\0';
    status.phase = OtaPhase::Error;
    status.bytesDone = 0;
    status.bytesTotal = 0;
    constexpr char error[] = "channel_save_failed";
    static_assert(sizeof(error) <= sizeof(status.error));
    std::memcpy(status.error, error, sizeof(error));
}
