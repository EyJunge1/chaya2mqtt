#include <climits>
#include <string>
#include <unity.h>

#include "ota/github_parse.hpp"
#include "ota/ota_health.hpp"
#include "ota/ota_json.hpp"
#include "ota/ota_queue_pure.hpp"
#include "ota/ota_url_allow.hpp"
#include "ota/version_cmp.hpp"

void test_ota_queue_check_keeps_pending_release() {
    TEST_ASSERT_FALSE(otaGithubCheckMayClearPendingRelease(true));
    TEST_ASSERT_TRUE(otaGithubCheckMayClearPendingRelease(false));
}

void test_ota_channel_switch_invalidates_retry() {
    OtaStatus status{};
    status.channel = OtaChannel::Beta;
    status.phase = OtaPhase::Error;
    otaSetAvailableRelease(status, "1", {"abcdef012345", "2026-01-01"});
    status.error[0] = 'x';
    bool pending = true;
    otaApplyChannel(status, pending, OtaChannel::Beta);
    TEST_ASSERT_TRUE(pending);
    TEST_ASSERT_EQUAL_STRING("1", status.availableVersion);
    TEST_ASSERT_EQUAL_STRING("abcdef012345", status.availableBuild.commit);
    otaApplyChannel(status, pending, OtaChannel::Stable);
    TEST_ASSERT_FALSE(pending);
    TEST_ASSERT_TRUE(status.channel == OtaChannel::Stable);
    TEST_ASSERT_TRUE(status.phase == OtaPhase::Idle);
    TEST_ASSERT_EQUAL_STRING("", status.availableVersion);
    TEST_ASSERT_EQUAL_STRING("", status.availableBuild.commit);
    TEST_ASSERT_EQUAL_STRING("", status.availableBuild.commitDate);
    TEST_ASSERT_EQUAL_STRING("", status.error);
}

void test_ota_failed_channel_save_invalidates_old_offer() {
    OtaStatus status{};
    status.channel = OtaChannel::Beta;
    status.phase = OtaPhase::Available;
    status.availableVersion[0] = '2';
    status.bytesTotal = 40;
    status.bytesDone = 20;
    bool pending = true;
    otaChannelSaveFailed(status, pending);
    TEST_ASSERT_FALSE(pending);
    TEST_ASSERT_EQUAL_STRING("", status.availableVersion);
    TEST_ASSERT_TRUE(status.channel == OtaChannel::Beta);
    TEST_ASSERT_TRUE(status.phase == OtaPhase::Error);
    TEST_ASSERT_EQUAL_STRING("channel_save_failed", status.error);
    TEST_ASSERT_EQUAL_UINT32(0, status.bytesTotal);
    TEST_ASSERT_EQUAL_UINT32(0, status.bytesDone);
}

void test_ota_health_window() {
    TEST_ASSERT_FALSE(otaHealthWindowElapsed(false, true, true, 1000UL, 40000UL));
    TEST_ASSERT_FALSE(otaHealthWindowElapsed(true, false, true, 1000UL, 40000UL));
    TEST_ASSERT_FALSE(otaHealthWindowElapsed(true, true, true, 0UL, 40000UL));
    // Settled offline (ContinueStaOnly): must not mark valid (STAB-03).
    TEST_ASSERT_FALSE(otaHealthWindowElapsed(true, true, false, 1000UL, 40000UL));
    TEST_ASSERT_FALSE(otaHealthWindowElapsed(true, true, true, 1000UL, 1000UL + kOtaHealthStableMs - 1UL));
    TEST_ASSERT_TRUE(otaHealthWindowElapsed(true, true, true, 1000UL, 1000UL + kOtaHealthStableMs));
    // STA linked after settle: same window from settledAt.
    TEST_ASSERT_TRUE(otaHealthWindowElapsed(true, true, true, 50UL, 50UL + kOtaHealthStableMs));
    // Unsigned wraparound: settledAt near max, now wrapped past window.
    const unsigned long settledNearWrap = ULONG_MAX - 1000UL;
    TEST_ASSERT_TRUE(otaHealthWindowElapsed(true, true, true, settledNearWrap, settledNearWrap + kOtaHealthStableMs));
}

void test_ota_version_compare() {
    TEST_ASSERT_TRUE(otaVersionIsNewer("v1.0.1", "1.0.0"));
    TEST_ASSERT_FALSE(otaVersionIsNewer("v1.0.0", "1.0.0"));
    TEST_ASSERT_FALSE(otaVersionIsNewer("v1.0.0", "1.0.1"));
    TEST_ASSERT_TRUE(otaVersionIsNewer("v1.0.0", "1.0.0-rc.1"));
    TEST_ASSERT_FALSE(otaVersionIsNewer("v1.0.0-rc.2", "1.0.0"));
    TEST_ASSERT_TRUE(otaVersionIsNewer("v1.0.0-rc.2", "1.0.0-rc.1"));
    TEST_ASSERT_TRUE(otaVersionIsRc("1.0.0-rc.1"));
    TEST_ASSERT_FALSE(otaVersionIsRc("1.0.0"));
    TEST_ASSERT_TRUE(otaVersionIsNewer("v2.0.0", "1.99.999"));
    TEST_ASSERT_TRUE(otaVersionIsNewer("v1.0.0", "dev"));
    TEST_ASSERT_FALSE(otaVersionIsNewer("v1.0", "0.9.0"));
    TEST_ASSERT_FALSE(otaVersionIsNewer("v1.0.0-rc.1-extra", "0.9.0"));
    TEST_ASSERT_TRUE(otaReleaseTagIsAllowed("v1.0.0"));
    TEST_ASSERT_TRUE(otaReleaseTagIsAllowed("v1.2.3-rc.1"));
    TEST_ASSERT_TRUE(otaReleaseTagIsAllowed("v0.1.0"));
    TEST_ASSERT_TRUE(otaReleaseTagIsAllowed("v10.20.30"));
    TEST_ASSERT_FALSE(otaReleaseTagIsAllowed("1.0.0"));
    TEST_ASSERT_FALSE(otaReleaseTagIsAllowed("V1.0.0"));
    TEST_ASSERT_FALSE(otaReleaseTagIsAllowed("v01.0.0"));
    TEST_ASSERT_FALSE(otaReleaseTagIsAllowed("v1.00.0"));
    TEST_ASSERT_FALSE(otaReleaseTagIsAllowed("v1.0.0-rc.0"));
    TEST_ASSERT_FALSE(otaReleaseTagIsAllowed("v1.0.0-RC.1"));
}

void test_ota_github_release_select() {
    const char *json = "["
                       "{\"tag_name\":\"v1.1.0-rc.1\",\"draft\":false,\"prerelease\":true,"
                       "\"assets\":[{\"name\":\"firmware.bin\"},{\"name\":\"firmware.sha512\"}]},"
                       "{\"tag_name\":\"v1.0.0\",\"draft\":false,\"prerelease\":false,"
                       "\"assets\":[{\"name\":\"firmware.bin\"},{\"name\":\"firmware.sha512\"}]}"
                       "]";

    char tag[64]{};
    bool isPre = false;
    TEST_ASSERT_TRUE(otaSelectReleaseFromListJson(json, true, tag, sizeof(tag), &isPre));
    TEST_ASSERT_EQUAL_STRING("v1.1.0-rc.1", tag);
    TEST_ASSERT_TRUE(isPre);

    TEST_ASSERT_TRUE(otaSelectReleaseFromListJson(json, false, tag, sizeof(tag), &isPre));
    TEST_ASSERT_EQUAL_STRING("v1.0.0", tag);
    TEST_ASSERT_FALSE(isPre);

    const char *onlyStable = "[{\"tag_name\":\"v1.0.0\",\"draft\":false,\"prerelease\":false}]";
    TEST_ASSERT_TRUE(otaSelectReleaseFromListJson(onlyStable, true, tag, sizeof(tag), &isPre, false));
    TEST_ASSERT_EQUAL_STRING("v1.0.0", tag);
    TEST_ASSERT_FALSE(isPre);

    TEST_ASSERT_TRUE(otaJsonHasAssetName(json, "firmware.bin"));
    TEST_ASSERT_TRUE(otaJsonHasAssetName(json, "firmware.sha512"));
    TEST_ASSERT_FALSE(otaJsonHasAssetName(json, "missing.bin"));
    TEST_ASSERT_FALSE(
        otaJsonHasAssetName("{\"name\":\"firmware.sha512\",\"assets\":[{\"name\":\"firmware.bin\"}]}", "firmware.sha512"));
    TEST_ASSERT_FALSE(otaJsonHasAssetName("{\"assets\":[{\"name\":\"firmware.bin\","
                                          "\"uploader\":{\"name\":\"firmware.sha512\"}}]}",
                                          "firmware.sha512"));

    const char *withDraft = "["
                            "{\"tag_name\":\"v1.2.0-rc.1\",\"draft\":true,\"prerelease\":true},"
                            "{\"tag_name\":\"v1.2.0-rc.2\",\"draft\":false,\"prerelease\":true}"
                            "]";
    TEST_ASSERT_TRUE(otaSelectReleaseFromListJson(withDraft, true, tag, sizeof(tag), &isPre, false));
    TEST_ASSERT_EQUAL_STRING("v1.2.0-rc.2", tag);

    const char *unordered = "["
                            "{\"body\":\"escaped tag_name v9.9.9\","
                            "\"prerelease\":true,\"draft\":false,\"tag_name\":\"v1.0.0-rc.1\"},"
                            "{\"draft\":false,\"tag_name\":\"v1.2.0-rc.3\",\"prerelease\":true},"
                            "{\"prerelease\":true,\"tag_name\":\"v1.2.0-rc.2\",\"draft\":false}"
                            "]";
    TEST_ASSERT_TRUE(otaSelectReleaseFromListJson(unordered, true, tag, sizeof(tag), &isPre, false));
    TEST_ASSERT_EQUAL_STRING("v1.2.0-rc.3", tag);

    bool value = false;
    TEST_ASSERT_FALSE(otaParseJsonBoolField("{\"draft\":trueish}", "draft", &value));
    TEST_ASSERT_TRUE(otaParseJsonBoolField("{\"nested\":{\"draft\":true},\"draft\":false}", "draft", &value));
    TEST_ASSERT_FALSE(value);
    char escaped[32]{};
    TEST_ASSERT_TRUE(otaParseJsonStringField("{\"tag_name\":\"v1.0.0\\\"x\"}", "tag_name", escaped, sizeof(escaped)));
    TEST_ASSERT_EQUAL_STRING("v1.0.0\"x", escaped);

    JsonDocument once;
    TEST_ASSERT_TRUE(otaDeserializeJson("{\"tag_name\":\"v1.0.0\",\"draft\":false,\"prerelease\":false,"
                                        "\"assets\":[{\"name\":\"firmware.bin\"},{\"name\":\"firmware.sha512\"}]}",
                                        once));
    const JsonVariantConst root = once.as<JsonVariantConst>();
    char onceTag[64]{};
    bool onceDraft = true;
    bool oncePre = true;
    TEST_ASSERT_TRUE(otaCopyJsonString(once["tag_name"], onceTag, sizeof(onceTag)));
    TEST_ASSERT_EQUAL_STRING("v1.0.0", onceTag);
    TEST_ASSERT_TRUE(otaParseJsonBoolField(root, "draft", &onceDraft));
    TEST_ASSERT_FALSE(onceDraft);
    TEST_ASSERT_TRUE(otaParseJsonBoolField(root, "prerelease", &oncePre));
    TEST_ASSERT_FALSE(oncePre);
    TEST_ASSERT_TRUE(otaReleaseHasRequiredAssets(root));
    TEST_ASSERT_TRUE(otaJsonHasAssetName(root, "firmware.bin"));

    JsonDocument listOnce;
    TEST_ASSERT_TRUE(otaDeserializeJson(json, listOnce));
    TEST_ASSERT_TRUE(otaSelectReleaseFromListJson(listOnce.as<JsonVariantConst>(), true, tag, sizeof(tag), &isPre));
    TEST_ASSERT_EQUAL_STRING("v1.1.0-rc.1", tag);
    TEST_ASSERT_TRUE(isPre);

    const char *newestWithoutAssets = "["
                                      "{\"tag_name\":\"v1.2.0-rc.1\",\"draft\":false,\"prerelease\":true},"
                                      "{\"tag_name\":\"v1.1.0-rc.1\",\"draft\":false,\"prerelease\":true,"
                                      "\"assets\":[{\"name\":\"firmware.bin\"},{\"name\":\"firmware.sha512\"}]}"
                                      "]";
    TEST_ASSERT_TRUE(otaSelectReleaseFromListJson(newestWithoutAssets, true, tag, sizeof(tag), &isPre, false));
    TEST_ASSERT_EQUAL_STRING("v1.2.0-rc.1", tag);
    TEST_ASSERT_TRUE(otaSelectReleaseFromListJson(newestWithoutAssets, true, tag, sizeof(tag), &isPre, true));
    TEST_ASSERT_EQUAL_STRING("v1.1.0-rc.1", tag);
    TEST_ASSERT_TRUE(isPre);

    const char *splitAssets = "["
                              "{\"tag_name\":\"v1.1.0\",\"draft\":false,\"prerelease\":false,"
                              "\"assets\":[{\"name\":\"firmware.bin\"}]},"
                              "{\"tag_name\":\"v1.0.0\",\"draft\":false,\"prerelease\":false,"
                              "\"assets\":[{\"name\":\"firmware.sha512\"}]}"
                              "]";
    JsonDocument splitDoc;
    TEST_ASSERT_TRUE(otaDeserializeJson(splitAssets, splitDoc));
    TEST_ASSERT_FALSE(otaReleaseHasRequiredAssets(splitDoc.as<JsonVariantConst>()));
    TEST_ASSERT_FALSE(otaSelectReleaseFromListJson(splitAssets, false, tag, sizeof(tag), &isPre, true));
}

void test_ota_release_selection_requires_exact_strings_and_flags() {
    const char *list = R"([{"tag_name":"v5.0.0","draft":false,"prerelease":true},
                           {"tag_name":"v4.0.0-rc.1","draft":false,"prerelease":false},
                           {"tag_name":"v3.0.0\u0000extra","draft":false,"prerelease":false},
                           {"tag_name":"v2.0.0","draft":false,"prerelease":false}])";
    char tag[32]{};
    bool pre = true;
    TEST_ASSERT_TRUE(otaSelectReleaseFromListJson(list, true, tag, sizeof(tag), &pre, false));
    TEST_ASSERT_EQUAL_STRING("v2.0.0", tag);
    TEST_ASSERT_FALSE(pre);
    TEST_ASSERT_FALSE(otaSelectReleaseFromListJson(list, true, tag, 6, &pre, false));
    TEST_ASSERT_EQUAL_STRING("", tag);
    JsonDocument doc;
    TEST_ASSERT_TRUE(otaDeserializeJson(R"({"assets":[{"name":"firmware.bin\u0000extra"},{"name":"firmware.sha512"}]})", doc));
    TEST_ASSERT_FALSE(otaReleaseHasRequiredAssets(doc.as<JsonVariantConst>()));
    TEST_ASSERT_FALSE(otaJsonHasAssetName(doc.as<JsonVariantConst>(), "firmware.bin"));
}

void test_ota_github_release_filter() {
    TEST_ASSERT_FALSE(otaGithubJsonRootIsArray(nullptr));
    TEST_ASSERT_FALSE(otaGithubJsonRootIsArray(""));
    TEST_ASSERT_FALSE(otaGithubJsonRootIsArray("  {\"tag_name\":\"v1.0.0\"}"));
    TEST_ASSERT_TRUE(otaGithubJsonRootIsArray("\n\t[{\"tag_name\":\"v1.0.0\"}]"));

    std::string json = "{\"tag_name\":\"v1.0.0\",\"draft\":false,\"prerelease\":false,"
                       "\"author\":{\"login\":\"bot\",\"name\":\"nope\"},"
                       "\"assets\":[{\"name\":\"firmware.bin\",\"uploader\":{\"name\":\"firmware.sha512\"}},"
                       "{\"name\":\"firmware.sha512\"}],\"body\":\"";
    json.append(20000, 'A');
    json += "\"}";

    JsonDocument doc;
    TEST_ASSERT_TRUE(otaDeserializeGithubReleaseJson(json.c_str(), doc, false));
    TEST_ASSERT_FALSE(doc.overflowed());
    TEST_ASSERT_TRUE(doc["body"].isNull());
    TEST_ASSERT_TRUE(doc["author"].isNull());
    TEST_ASSERT_TRUE(doc["assets"][0]["uploader"].isNull());
    char tag[64]{};
    TEST_ASSERT_TRUE(otaCopyJsonString(doc["tag_name"], tag, sizeof(tag)));
    TEST_ASSERT_EQUAL_STRING("v1.0.0", tag);
    bool draft = true;
    bool pre = true;
    TEST_ASSERT_TRUE(otaParseJsonBoolField(doc.as<JsonVariantConst>(), "draft", &draft));
    TEST_ASSERT_FALSE(draft);
    TEST_ASSERT_TRUE(otaParseJsonBoolField(doc.as<JsonVariantConst>(), "prerelease", &pre));
    TEST_ASSERT_FALSE(pre);
    TEST_ASSERT_TRUE(otaReleaseHasRequiredAssets(doc.as<JsonVariantConst>()));
    TEST_ASSERT_FALSE(otaJsonHasAssetName(doc.as<JsonVariantConst>(), "firmware.factory.bin"));

    std::string list = "[{\"tag_name\":\"v1.1.0-rc.1\",\"draft\":false,\"prerelease\":true,"
                       "\"body\":\"";
    list.append(20000, 'B');
    list += "\",\"assets\":[{\"name\":\"firmware.bin\"},{\"name\":\"firmware.sha512\"}]},"
            "{\"tag_name\":\"v1.0.0\",\"draft\":false,\"prerelease\":false,"
            "\"assets\":[{\"name\":\"firmware.bin\"}]}]";
    TEST_ASSERT_TRUE(otaSelectReleaseFromListJson(list.c_str(), true, tag, sizeof(tag), &pre, true));
    TEST_ASSERT_EQUAL_STRING("v1.1.0-rc.1", tag);
    TEST_ASSERT_TRUE(pre);
    TEST_ASSERT_FALSE(otaSelectReleaseFromListJson(list.c_str(), false, tag, sizeof(tag), &pre, true));
}

void test_ota_download_url_allowlist() {
    TEST_ASSERT_TRUE(otaReleaseDownloadUrlAllowed("https://github.com/EyJunge1/chaya2mqtt/releases/download/v1.0.0/firmware.bin",
                                                  OtaDownloadAsset::Firmware));
    TEST_ASSERT_TRUE(otaReleaseDownloadUrlAllowed("https://github.com/EyJunge1/chaya2mqtt/releases/download/v1.0.0-rc.1/"
                                                  "firmware.sha512",
                                                  OtaDownloadAsset::Sha512));
    TEST_ASSERT_FALSE(otaReleaseDownloadUrlAllowed(
        "https://github.com/EyJunge1/chaya2mqtt/releases/download/v1.0.0/firmware.sha256", OtaDownloadAsset::Sha512));
    TEST_ASSERT_FALSE(otaReleaseDownloadUrlAllowed("http://github.com/EyJunge1/chaya2mqtt/releases/download/v1.0.0/firmware.bin",
                                                   OtaDownloadAsset::Firmware));
    TEST_ASSERT_FALSE(otaReleaseDownloadUrlAllowed(
        "https://evil.example/EyJunge1/chaya2mqtt/releases/download/v1.0.0/firmware.bin", OtaDownloadAsset::Firmware));
    TEST_ASSERT_FALSE(otaReleaseDownloadUrlAllowed(
        "https://github.com/EyJunge1/chaya2mqtt/releases/download/v01.0.0/firmware.bin", OtaDownloadAsset::Firmware));
    TEST_ASSERT_FALSE(otaReleaseDownloadUrlAllowed("https://github.com/EyJunge1/chaya2mqtt/releases/download/v1.0.0/"
                                                   "firmware.factory.bin",
                                                   OtaDownloadAsset::Firmware));
    TEST_ASSERT_FALSE(otaReleaseDownloadUrlAllowed(
        "https://github.com/EyJunge1/chaya2mqtt/releases/download/v1.0.0/../firmware.bin", OtaDownloadAsset::Firmware));
    TEST_ASSERT_FALSE(otaReleaseDownloadUrlAllowed(
        "https://github.com/EyJunge1/chaya2mqtt/releases/download/v1.0.0/firmware.bin?x=1", OtaDownloadAsset::Firmware));
    TEST_ASSERT_FALSE(otaReleaseDownloadUrlAllowed(
        "https://github.com/EyJunge1/chaya2mqtt/releases/download/v1.0.0/firmware.bin#frag", OtaDownloadAsset::Firmware));

    TEST_ASSERT_TRUE(
        otaReleaseDownloadRedirectUrlAllowed("https://github.com/EyJunge1/chaya2mqtt/releases/download/v1.0.0/firmware.bin"));
    TEST_ASSERT_TRUE(
        otaReleaseDownloadRedirectUrlAllowed("https://objects.githubusercontent.com/github-production-release-asset/1/abc"));
    TEST_ASSERT_TRUE(otaReleaseDownloadRedirectUrlAllowed(
        "https://release-assets.githubusercontent.com/github-production-release-asset/1/abc?sig=x"));
    TEST_ASSERT_FALSE(
        otaReleaseDownloadRedirectUrlAllowed("http://objects.githubusercontent.com/github-production-release-asset/1/abc"));
    TEST_ASSERT_FALSE(otaReleaseDownloadRedirectUrlAllowed("https://evil.example/objects.githubusercontent.com/x"));
    TEST_ASSERT_FALSE(otaReleaseDownloadRedirectUrlAllowed("https://user:pass@objects.githubusercontent.com/x"));
}

void test_ota_build_from_selected_release() {
    JsonDocument doc;
    TEST_ASSERT_TRUE(otaDeserializeGithubReleaseJson(R"([
        {"tag_name":"v2.0.0-rc.2","draft":true,"prerelease":true,"assets":[{"name":"firmware.bin"},{"name":"firmware.sha512"},{"name":"build-aaaaaaaaaaaa-2025-01-01.txt"}]},
        {"tag_name":"v2.0.0-rc.1","draft":false,"prerelease":true,"assets":[{"name":"firmware.bin"},{"name":"firmware.sha512"},{"name":"build-bbbbbbbbbbbb-2025-01-02.txt"}]},
        {"tag_name":"v2.0.0-rc.2","draft":false,"prerelease":true,"assets":[{"name":"firmware.bin"},{"name":"firmware.sha512"},{"name":"build-012345abcdef-2025-01-03.txt"}]},
        {"tag_name":"v1.0.0","draft":false,"prerelease":false,"assets":[{"name":"firmware.bin"},{"name":"firmware.sha512"}]}
    ])",
                                                     doc));
    char tag[64]{};
    OtaBuildInfo build{};
    TEST_ASSERT_TRUE(otaSelectReleaseFromListJson(doc.as<JsonVariantConst>(), true, tag, sizeof(tag), nullptr, true, &build));
    TEST_ASSERT_EQUAL_STRING("v2.0.0-rc.2", tag);
    TEST_ASSERT_EQUAL_STRING("012345abcdef", build.commit);
    TEST_ASSERT_EQUAL_STRING("2025-01-03", build.commitDate);
    TEST_ASSERT_TRUE(otaSelectReleaseFromListJson(doc.as<JsonVariantConst>(), false, tag, sizeof(tag), nullptr, true, &build));
    TEST_ASSERT_EQUAL_STRING("v1.0.0", tag);
    TEST_ASSERT_EQUAL_STRING("", build.commit);
    TEST_ASSERT_EQUAL_STRING("", build.commitDate);
}

void test_ota_optional_build_marker_and_status() {
    JsonDocument doc;
    TEST_ASSERT_TRUE(otaDeserializeGithubReleaseJson(R"({"tag_name":"v1.2.3","assets":[
        {"name":"firmware.bin"},{"name":"firmware.sha512"},
        {"name":"build-012345abcdeF-2024-02-29.txt"},{"name":"build-012345abcdeg-2024-02-29.txt"},
        {"name":"build-012345abcde-2024-02-29.txt"},{"name":"build-012345abcdef-2025-02-29.txt"},
        {"name":"build-012345abcdef-2024/02/29.txt"},{"name":"build-012345abcdef-2024-02-29.txt\u0000x"}
    ]})",
                                                     doc));
    const auto release = doc.as<JsonVariantConst>();
    TEST_ASSERT_TRUE(otaReleaseHasRequiredAssets(release));
    TEST_ASSERT_EQUAL_STRING("", otaReleaseBuildInfo(release).commit);
    doc["assets"].add<JsonObject>()["name"] = "build-abcdef012345-2024-02-29.txt";
    OtaStatus status{};
    otaSetAvailableRelease(status, "1.2.3", otaReleaseBuildInfo(release));
    JsonDocument json;
    auto obj = json.to<JsonObject>();
    otaFillAvailableJson(obj, status.availableVersion, status.availableBuild);
    TEST_ASSERT_EQUAL_STRING("1.2.3", obj["availableVersion"].as<const char *>());
    TEST_ASSERT_EQUAL_STRING("abcdef012345", obj["availableCommit"].as<const char *>());
    TEST_ASSERT_EQUAL_STRING("2024-02-29", obj["availableCommitDate"].as<const char *>());
    otaSetAvailableRelease(status, "1.2.4");
    otaFillAvailableJson(obj, status.availableVersion, status.availableBuild);
    TEST_ASSERT_TRUE(obj["availableCommit"].isNull());
    TEST_ASSERT_TRUE(obj["availableCommitDate"].isNull());
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_ota_build_from_selected_release);
    RUN_TEST(test_ota_optional_build_marker_and_status);
    RUN_TEST(test_ota_failed_channel_save_invalidates_old_offer);
    RUN_TEST(test_ota_version_compare);
    RUN_TEST(test_ota_channel_switch_invalidates_retry);
    RUN_TEST(test_ota_release_selection_requires_exact_strings_and_flags);
    RUN_TEST(test_ota_github_release_select);
    RUN_TEST(test_ota_github_release_filter);
    RUN_TEST(test_ota_download_url_allowlist);
    RUN_TEST(test_ota_health_window);
    RUN_TEST(test_ota_queue_check_keeps_pending_release);
    return UNITY_END();
}
