#pragma once

#include <ArduinoJson.h>
#include <cstddef>
#include <cstring>

/** Reject embedded NULs: settings and credentials are stored as C strings. */
inline auto adminCopyJsonString(JsonVariantConst value, char *out, size_t capacity) -> bool {
    const auto text = value.as<JsonString>();
    if (out == nullptr || text.c_str() == nullptr || text.size() >= capacity ||
        std::memchr(text.c_str(), '\0', text.size()) != nullptr) {
        return false;
    }
    std::memcpy(out, text.c_str(), text.size());
    out[text.size()] = '\0';
    return true;
}
