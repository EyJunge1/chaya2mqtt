#pragma once

#include "ota.hpp"

#include <cstdint>

struct OtaReleaseInfo {
    char tag[64]{};
    char version[64]{}; // tag without leading 'v'
    OtaBuildInfo build{};
    char binUrl[256]{};
    char sha512Url[256]{};
    OtaChannel channel = OtaChannel::Stable;
    bool isPrerelease = false;
};

enum class GithubCheckResult : uint8_t {
    ApiError = 0,
    ParsedNoUpgrade = 1,
    ParsedUpgradeAvail = 2,
};

/** Resolve the newest release for `channel` and compare against kAppVersion. */
auto otaGithubEvaluateChannel(OtaChannel channel, OtaReleaseInfo *out) -> GithubCheckResult;
