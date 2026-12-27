#pragma once

#include "ota.hpp"
#include "version_cmp.hpp"

#include <ArduinoJson.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <string_view>
#include <utility>

/** GitHub release JSON helpers (ArduinoJson, header-only, native-testable). */

enum class OtaJsonError : uint8_t { Invalid };

template <typename T> using OtaJsonResult = std::expected<T, OtaJsonError>;

[[nodiscard]] inline auto otaDeserializeJson(const char *json, JsonDocument &doc) -> bool {
    if (json == nullptr) {
        return false;
    }
    return deserializeJson(doc, json) == DeserializationError::Ok && !doc.overflowed();
}

[[nodiscard]] inline auto otaGithubJsonRootIsArray(const char *json) -> bool {
    if (json == nullptr) {
        return false;
    }
    for (const char *p = json; *p != '\0'; ++p) {
        if (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') {
            continue;
        }
        return *p == '[';
    }
    return false;
}

/** Keep only tag_name / draft / prerelease / assets[].name (object or list root). */
inline void otaFillGithubReleaseFilter(JsonDocument &filter, bool list) {
    filter.clear();
    JsonObject rel = list ? filter[0].to<JsonObject>() : filter.to<JsonObject>();
    rel["tag_name"] = true;
    rel["draft"] = true;
    rel["prerelease"] = true;
    rel["assets"][0]["name"] = true;
}

template <typename TInput>
[[nodiscard]] inline auto otaDeserializeGithubReleaseJson(TInput &&input, JsonDocument &doc, bool list) -> bool {
    JsonDocument filter;
    otaFillGithubReleaseFilter(filter, list);
    return deserializeJson(doc, std::forward<TInput>(input), DeserializationOption::Filter(filter)) == DeserializationError::Ok &&
           !doc.overflowed();
}

[[nodiscard]] inline auto otaDeserializeGithubReleaseJson(const char *json, JsonDocument &doc) -> bool {
    if (json == nullptr) {
        return false;
    }
    return otaDeserializeGithubReleaseJson(json, doc, otaGithubJsonRootIsArray(json));
}

[[nodiscard]] inline auto otaCopyJsonString(JsonVariantConst v, char *out, size_t outLen) -> OtaJsonResult<void> {
    if (out == nullptr || outLen == 0U) {
        return std::unexpected(OtaJsonError::Invalid);
    }
    out[0] = '\0';
    if (!v.is<const char *>()) {
        return std::unexpected(OtaJsonError::Invalid);
    }
    const auto value = v.as<JsonString>();
    const char *s = value.c_str();
    if (s == nullptr || value.size() == 0U || value.size() >= outLen || strlen(s) != value.size()) {
        return std::unexpected(OtaJsonError::Invalid);
    }
    strlcpy(out, s, outLen);
    return {};
}

[[nodiscard]] inline auto otaParseJsonStringField(const char *json, const char *key, char *out, size_t outLen)
    -> OtaJsonResult<void> {
    if (json == nullptr || key == nullptr || out == nullptr || outLen == 0U) {
        return std::unexpected(OtaJsonError::Invalid);
    }
    out[0] = '\0';
    JsonDocument doc;
    if (!otaDeserializeJson(json, doc)) {
        return std::unexpected(OtaJsonError::Invalid);
    }
    return otaCopyJsonString(doc[key], out, outLen);
}

[[nodiscard]] inline auto otaParseJsonBoolField(JsonVariantConst obj, const char *key) -> OtaJsonResult<bool> {
    if (key == nullptr) {
        return std::unexpected(OtaJsonError::Invalid);
    }
    const JsonVariantConst v = obj[key];
    if (!v.is<bool>()) {
        return std::unexpected(OtaJsonError::Invalid);
    }
    return v.as<bool>();
}

[[nodiscard]] inline auto otaParseJsonBoolField(const char *json, const char *key) -> OtaJsonResult<bool> {
    if (json == nullptr || key == nullptr) {
        return std::unexpected(OtaJsonError::Invalid);
    }
    JsonDocument doc;
    if (!otaDeserializeJson(json, doc)) {
        return std::unexpected(OtaJsonError::Invalid);
    }
    return otaParseJsonBoolField(doc.as<JsonVariantConst>(), key);
}

/** Legacy out-pointer wrappers for call sites that still write through bool*. */
[[nodiscard]] inline auto otaParseJsonBoolField(JsonVariantConst obj, const char *key, bool *out) -> bool {
    const auto r = otaParseJsonBoolField(obj, key);
    if (!r.has_value() || out == nullptr) {
        return false;
    }
    *out = *r;
    return true;
}

[[nodiscard]] inline auto otaParseJsonBoolField(const char *json, const char *key, bool *out) -> bool {
    const auto r = otaParseJsonBoolField(json, key);
    if (!r.has_value() || out == nullptr) {
        return false;
    }
    *out = *r;
    return true;
}

inline auto otaJsonArrayHasAssetName(JsonArrayConst assets, const char *assetName) -> bool {
    if (assets.isNull() || assetName == nullptr) {
        return false;
    }
    for (JsonObjectConst asset : assets) {
        if (asset["name"].as<JsonString>() == JsonString(assetName)) {
            return true;
        }
    }
    return false;
}

inline auto otaJsonHasAssetName(JsonVariantConst root, const char *assetName) -> bool {
    if (assetName == nullptr || assetName[0] == '\0') {
        return false;
    }
    if (root.is<JsonArrayConst>()) {
        for (JsonObjectConst rel : root.as<JsonArrayConst>()) {
            if (otaJsonArrayHasAssetName(rel["assets"].as<JsonArrayConst>(), assetName)) {
                return true;
            }
        }
        return false;
    }
    if (root.is<JsonObjectConst>()) {
        return otaJsonArrayHasAssetName(root["assets"].as<JsonArrayConst>(), assetName);
    }
    return false;
}

inline auto otaJsonHasAssetName(const char *json, const char *assetName) -> bool {
    if (json == nullptr || assetName == nullptr || assetName[0] == '\0') {
        return false;
    }
    JsonDocument doc;
    if (!otaDeserializeGithubReleaseJson(json, doc)) {
        return false;
    }
    return otaJsonHasAssetName(doc.as<JsonVariantConst>(), assetName);
}

inline auto otaReleaseHasRequiredAssets(JsonVariantConst root) -> bool {
    if (!root.is<JsonObjectConst>()) {
        return false;
    }
    bool hasBin = false;
    bool hasSha = false;
    for (JsonObjectConst asset : root["assets"].as<JsonArrayConst>()) {
        const auto name = asset["name"].as<JsonString>();
        if (!hasBin && name == JsonString("firmware.bin")) {
            hasBin = true;
        } else if (!hasSha && name == JsonString("firmware.sha512")) {
            hasSha = true;
        }
        if (hasBin && hasSha) {
            return true;
        }
    }
    return false;
}

[[nodiscard]] inline auto otaReleaseBuildInfo(JsonVariantConst release) -> OtaBuildInfo {
    for (JsonObjectConst asset : release["assets"].as<JsonArrayConst>()) {
        const auto raw = asset["name"].as<JsonString>();
        if (raw.size() != sizeof("build-0123456789ab-YYYY-MM-DD.txt") - 1U) {
            continue;
        }
        const std::string_view name{raw.c_str(), raw.size()};
        const auto commit = name.substr(6, 12);
        const auto date = name.substr(19, 10);
        if (!name.starts_with("build-") || name[18] != '-' || !name.ends_with(".txt") ||
            commit.find_first_not_of("0123456789abcdef") != std::string_view::npos) {
            continue;
        }
        unsigned parts[3]{};
        size_t part = 0;
        bool valid = true;
        for (size_t i = 0; i < date.size(); ++i) {
            if ((i == 4 || i == 7) && date[i] == '-') {
                ++part;
            } else if (i != 4 && i != 7 && date[i] >= '0' && date[i] <= '9') {
                parts[part] = parts[part] * 10U + static_cast<unsigned>(date[i] - '0');
            } else {
                valid = false;
                break;
            }
        }
        const std::chrono::year_month_day day{std::chrono::year{static_cast<int>(parts[0])}, std::chrono::month{parts[1]},
                                              std::chrono::day{parts[2]}};
        if (!valid || parts[0] == 0 || !day.ok()) {
            continue;
        }
        OtaBuildInfo build{};
        commit.copy(build.commit, commit.size());
        date.copy(build.commitDate, date.size());
        return build;
    }
    return {};
}

/**
 * Select release tag from a GitHub /releases JSON array.
 * preferPrerelease=true: newest non-draft prerelease, else newest non-draft stable.
 * preferPrerelease=false: newest non-draft stable.
 * requireAssets: skip releases that lack firmware.bin + firmware.sha512.
 */
inline auto otaSelectReleaseFromListJson(JsonVariantConst root, bool preferPrerelease, char *tagOut, size_t tagLen,
                                         bool *outIsPrerelease, bool requireAssets = true, OtaBuildInfo *build = nullptr)
    -> bool {
    if (build != nullptr) {
        *build = {};
    }
    if (tagOut == nullptr || tagLen == 0U) {
        return false;
    }
    tagOut[0] = '\0';
    if (outIsPrerelease != nullptr) {
        *outIsPrerelease = false;
    }
    if (!root.is<JsonArrayConst>()) {
        return false;
    }

    char bestStable[64]{};
    char bestPrerelease[64]{};
    JsonObjectConst stableRelease, prereleaseRelease;

    for (JsonObjectConst rel : root.as<JsonArrayConst>()) {
        if (!rel["tag_name"].is<const char *>() || !rel["draft"].is<bool>() || !rel["prerelease"].is<bool>()) {
            continue;
        }
        char tag[64]{};
        const bool draft = rel["draft"].as<bool>();
        const bool pre = rel["prerelease"].as<bool>();
        if (draft || !otaCopyJsonString(rel["tag_name"], tag, sizeof(tag)) || !otaReleaseTagIsAllowed(tag) ||
            otaVersionIsRc(tag) != pre) {
            continue;
        }
        if (requireAssets && !otaReleaseHasRequiredAssets(rel)) {
            continue;
        }
        char *best = pre ? bestPrerelease : bestStable;
        if (best[0] == '\0' || otaVersionIsNewer(tag, best)) {
            strlcpy(best, tag, 64U);
            (pre ? prereleaseRelease : stableRelease) = rel;
        }
    }

    const bool usePrerelease = preferPrerelease && bestPrerelease[0] != '\0';
    const char *selected = usePrerelease ? bestPrerelease : bestStable;
    if (selected[0] == '\0' || strlen(selected) >= tagLen) {
        return false;
    }
    strlcpy(tagOut, selected, tagLen);
    if (build != nullptr) {
        *build = otaReleaseBuildInfo(usePrerelease ? prereleaseRelease : stableRelease);
    }
    if (outIsPrerelease != nullptr) {
        *outIsPrerelease = usePrerelease;
    }
    return true;
}

inline auto otaSelectReleaseFromListJson(const char *json, bool preferPrerelease, char *tagOut, size_t tagLen,
                                         bool *outIsPrerelease, bool requireAssets = true) -> bool {
    if (json == nullptr || tagOut == nullptr || tagLen == 0U) {
        return false;
    }
    tagOut[0] = '\0';
    if (outIsPrerelease != nullptr) {
        *outIsPrerelease = false;
    }
    JsonDocument doc;
    if (!otaDeserializeGithubReleaseJson(json, doc, true)) {
        return false;
    }
    return otaSelectReleaseFromListJson(doc.as<JsonVariantConst>(), preferPrerelease, tagOut, tagLen, outIsPrerelease,
                                        requireAssets);
}
