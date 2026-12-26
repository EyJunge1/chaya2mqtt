#include "identity/device_identity.hpp"

#include "config/nvs_keys.hpp"
#include "config/nvs_utils.hpp"
#include "identity/device_identity_pure.hpp"
#include "util/log_tag.hpp"

#include <atomic>
#include <cstdint>
#include <cstring>

#include <Preferences.h>
#include <esp_log.h>
#include <esp_random.h>
#include <nvs.h>

DEFINE_LOG_TAG("DEV_ID");

namespace {

char s_cachedId[kDeviceIdBufLen]{};
std::atomic<bool> s_cached{false};

bool idFromRandom(char *out, size_t outLen) {
    uint8_t rnd[3] = {};
    esp_fill_random(rnd, sizeof(rnd));
    return deviceIdFormatFromBytes(rnd, out, outLen);
}

bool persistDeviceId(Preferences &prefs, const char *id) {
    if (app_nvs::writesBlocked(kNvsNsCfg)) {
        return false;
    }
    if (!prefs.begin(kNvsNsCfg, false)) {
        return false;
    }
    const size_t written = prefs.putString(kNvsKeyCfgDeviceId, id);
    prefs.end();
    return written >= kDeviceIdHexLen;
}

void ensureDeviceIdLocked(char *out, size_t outLen) {
    out[0] = '\0';

    char stored[kDeviceIdBufLen]{};
    size_t length = sizeof(stored);
    nvs_handle_t handle{};
    esp_err_t result = nvs_open(kNvsNsCfg, NVS_READONLY, &handle);
    if (result == ESP_OK) {
        result = nvs_get_str(handle, kNvsKeyCfgDeviceId, stored, &length);
        nvs_close(handle);
    }
    switch (deviceIdLoadDecision(result, ESP_ERR_NVS_NOT_FOUND, stored, length)) {
    case DeviceIdLoad::UseStored:
        std::memcpy(out, stored, sizeof(stored));
        return;
    case DeviceIdLoad::Retry:
        ESP_LOGE(TAG, "Cannot load valid device_id (NVS result %d); leaving storage unchanged", result);
        return;
    case DeviceIdLoad::Create:
        break;
    }

    char generated[kDeviceIdBufLen]{};
    if (!idFromRandom(generated, sizeof(generated))) {
        return;
    }
    ESP_LOGI(TAG, "Created random device id: %s", generated);

    Preferences prefs;
    if (!persistDeviceId(prefs, generated)) {
        ESP_LOGW(TAG, "device_id NVS write failed; using RAM-only id %s until reboot", generated);
    }
    std::memcpy(out, generated, kDeviceIdBufLen);
}

} // namespace

void buildDeviceId(char *out, size_t outLen) {
    if (out == nullptr || outLen < kDeviceIdBufLen) {
        if (out != nullptr && outLen > 0U) {
            out[0] = '\0';
        }
        return;
    }

    // Cache hit: no g_nvsMutex (BUG-WEB-10). Publish s_cachedId before s_cached=true.
    if (s_cached.load(std::memory_order_acquire)) {
        std::memcpy(out, s_cachedId, kDeviceIdBufLen);
        return;
    }

    {
        app_nvs::ScopedNvsLock lock;
        if (!s_cached.load(std::memory_order_relaxed)) {
            ensureDeviceIdLocked(s_cachedId, sizeof(s_cachedId));
            if (deviceIdSyntaxOk(s_cachedId)) {
                s_cached.store(true, std::memory_order_release);
            }
        }
        if (s_cached.load(std::memory_order_relaxed)) {
            std::memcpy(out, s_cachedId, kDeviceIdBufLen);
            return;
        }
    }

    out[0] = '\0';
}

void deviceIdentityResetRamAfterFactoryClear() {
    s_cached.store(false, std::memory_order_release);
    s_cachedId[0] = '\0';
}
