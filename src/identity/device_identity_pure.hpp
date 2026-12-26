#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>

#include "constants.hpp"
#include "util/format_buf.hpp"

enum class DeviceIdFormatError : uint8_t { BadArgs, FormatFailed };

/** Format 3 bytes as 6 lowercase hex chars. */
[[nodiscard]] inline auto deviceIdFormatFromBytes(std::span<const uint8_t, 3> bytes, std::span<char> out)
    -> std::expected<void, DeviceIdFormatError> {
    if (out.size() < kDeviceIdBufLen) {
        if (!out.empty()) {
            out[0] = '\0';
        }
        return std::unexpected(DeviceIdFormatError::BadArgs);
    }
    if (!formatToBuf(out, "{:02x}{:02x}{:02x}", bytes[0], bytes[1], bytes[2]) || !deviceIdSyntaxOk(out.data())) {
        out[0] = '\0';
        return std::unexpected(DeviceIdFormatError::FormatFailed);
    }
    return {};
}

/** C-array / pointer overload for existing call sites. */
[[nodiscard]] inline auto deviceIdFormatFromBytes(const uint8_t bytes[3], char *out, size_t outLen) -> bool {
    if (bytes == nullptr || out == nullptr) {
        if (out != nullptr && outLen > 0U) {
            out[0] = '\0';
        }
        return false;
    }
    return deviceIdFormatFromBytes(std::span<const uint8_t, 3>{bytes, 3}, std::span<char>{out, outLen}).has_value();
}

// Only a confirmed missing namespace/key permits generation. A failed read must stay retryable.
enum class DeviceIdLoad : uint8_t { UseStored, Create, Retry };

inline auto deviceIdLoadDecision(int result, int notFound, const char *stored, size_t length) -> DeviceIdLoad {
    if (result == notFound) {
        return DeviceIdLoad::Create;
    }
    return result == 0 && length == kDeviceIdBufLen && deviceIdSyntaxOk(stored) ? DeviceIdLoad::UseStored : DeviceIdLoad::Retry;
}
