#pragma once

#if __has_include("chaya_git_version.hpp")
#include "chaya_git_version.hpp"
#else
#define CHAYA_COMMIT "unknown"
#define CHAYA_COMMIT_DATE "unknown"
#endif

inline constexpr const char kAppCommit[] = CHAYA_COMMIT;
inline constexpr const char kAppCommitDate[] = CHAYA_COMMIT_DATE;

/** Local SemVer without leading 'v' (e.g. 1.0.0 or 1.0.0-rc.1). Use "dev" until a release.
 *  Release CI checks this string equals the Git tag (minus `v`). Keep on one line.
 */
inline constexpr const char kAppVersion[] = "0.5.0";
