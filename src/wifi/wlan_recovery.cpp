#include "wlan.hpp"

#include "wlan_config.hpp"
#include "wlan_internal.hpp"
#include "wlan_recovery.hpp"
#include "wlan_soft_reconnect.hpp"

#include "async/system_lifecycle.hpp"
#include "config/nvs_keys.hpp"
#include "config/nvs_utils.hpp"
#include "ota/ota.hpp"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <nvs.h>
#include <time.h>

#include "util/log_tag.hpp"

DEFINE_LOG_TAG("WIFI");

namespace {

constexpr const char kNvsKeyWifiRecDay[] = "rec_day";
constexpr const char kNvsKeyWifiRecRest[] = "rec_rst";

constexpr const char kBudgetKey[] = "rec_budget";
RecoveryBudgetCache s_budget{};

uint32_t recoveryDay() {
    const time_t now = time(nullptr);
    return now > 1700000000 ? static_cast<uint32_t>(now / 86400) : 0U;
}

bool readBudget(nvs_handle_t handle, RecoveryRestartNote &note) {
    uint64_t packed = 0;
    const esp_err_t err = nvs_get_u64(handle, kBudgetKey, &packed);
    if (err == ESP_OK) {
        note = recoveryUnpackNote(packed);
        return true;
    }
    if (err != ESP_ERR_NVS_NOT_FOUND) {
        return false;
    }
    // Preserve the legacy budget until the first successful single-key write.
    const esp_err_t dayErr = nvs_get_u32(handle, kNvsKeyWifiRecDay, &note.day);
    const esp_err_t countErr = nvs_get_u8(handle, kNvsKeyWifiRecRest, &note.n);
    return (dayErr == ESP_OK && countErr == ESP_OK) || (dayErr == ESP_ERR_NVS_NOT_FOUND && countErr == ESP_ERR_NVS_NOT_FOUND);
}

uint8_t recoveryRestartsUsedToday(unsigned long nowMs) {
    const uint32_t day = recoveryDay();
    if (day == 0U) {
        return kWlanRecoveryMaxRestartsPerDay;
    }
    if (s_budget.needsRead(day, nowMs)) {
        app_nvs::ScopedNvsLock lock;
        nvs_handle_t handle{};
        RecoveryRestartNote note{};
        s_budget = {day, kWlanRecoveryMaxRestartsPerDay, nowMs};
        if (nvs_open(kNvsNsWifi, NVS_READONLY, &handle) == ESP_OK) {
            if (readBudget(handle, note)) {
                s_budget.used = recoveryRestartsUsed(day, note.day, note.n);
            }
            nvs_close(handle);
        }
    }
    return s_budget.used;
}

bool recoveryNoteRestart() {
    // After shutdown claim: recheck under the NVS lock, never charge a stale snapshot.
    app_nvs::ScopedNvsLock lock;
    const uint32_t day = recoveryDay();
    s_budget = {day, kWlanRecoveryMaxRestartsPerDay, millis()};
    nvs_handle_t handle{};
    if (day == 0U || nvs_open(kNvsNsWifi, NVS_READWRITE, &handle) != ESP_OK) {
        return false;
    }
    RecoveryRestartNote stored{};
    const bool saved = readBudget(handle, stored) && s_budget.reserve(stored, [&](uint64_t packed) {
        return nvs_set_u64(handle, kBudgetKey, packed) == ESP_OK && nvs_commit(handle) == ESP_OK;
    });
    nvs_close(handle);
    return saved;
}

} // namespace

void wlanRecoveryServiceLoop() {
    static WlanRecoveryState s_recovery{};

    if (!s_wifiSetupComplete.load(std::memory_order_acquire) || !s_bootWifiSettled.load(std::memory_order_acquire) ||
        s_epdRefreshActive.load(std::memory_order_acquire)) {
        return;
    }

    const bool apMode = g_apMode.load(std::memory_order_relaxed);
    const bool connected = wlanStaConnectedOk();
    const bool hasCreds = s_activeWlanConfig.ssid[0] != '\0';
    const bool otaBlock = otaBlocksDestructiveAction();
    const unsigned long nowMs = millis();
    const unsigned long uptimeMs = static_cast<unsigned long>(esp_timer_get_time() / 1000LL);
    const bool restartPossible = !apMode && !connected && hasCreds && !otaBlock &&
                                 uptimeMs >= kWlanRecoveryMinUptimeBeforeRestartMs && s_recovery.linkDownSinceMs != 0UL &&
                                 nowMs - s_recovery.linkDownSinceMs >= kWlanRecoveryRestartAfterMs;
    const uint8_t restartsUsed = restartPossible ? recoveryRestartsUsedToday(nowMs) : 0U;

    const unsigned long lastForcedBeforeDecide = s_recovery.lastForcedReassocMs;
    const WlanRecoveryAction action = wlanRecoveryDecide(apMode, connected, otaBlock, hasCreds, nowMs, uptimeMs, s_recovery,
                                                         restartsUsed, kWlanRecoveryMaxRestartsPerDay);

#if defined(CORE_DEBUG_LEVEL) && CORE_DEBUG_LEVEL >= 2
    const unsigned long downFor = (s_recovery.linkDownSinceMs != 0UL) ? (nowMs - s_recovery.linkDownSinceMs) : 0UL;
#endif

    switch (action) {
    case WlanRecoveryAction::None:
        break;
    case WlanRecoveryAction::ForcedReassoc:
        if (s_wifiScanInProgress.load(std::memory_order_acquire)) {
            // STAB-07 / BUG-NET-03: do not disconnect+begin while a scan owns the STA iface.
            // No pending flag — undo decide's cooldown stamp so the next loop can retry.
            s_recovery.lastForcedReassocMs = lastForcedBeforeDecide;
            ESP_LOGD(TAG, "WLAN recovery deferred (scan in progress)");
            break;
        }
        ESP_LOGW(TAG, "WLAN recovery action=ForcedReassoc downFor=%lu ms otaBlock=%d restarts=%u", downFor, otaBlock ? 1 : 0,
                 static_cast<unsigned>(restartsUsed));
        if (wlanForceCallerShouldUndo(wlanForceStaReassoc("recovery"))) {
            s_recovery.lastForcedReassocMs = lastForcedBeforeDecide;
        }
        break;
    case WlanRecoveryAction::Restart:
        if (s_epdRefreshActive.load(std::memory_order_acquire)) {
            ESP_LOGD(TAG, "WLAN recovery restart deferred (EPD)");
            break;
        }
        if (g_factoryResetQueued.load(std::memory_order_acquire) || g_systemShutdownInProgress.load(std::memory_order_acquire)) {
            ESP_LOGW(TAG, "WLAN recovery restart skipped — factory or shutdown in progress");
            break;
        }
        if (otaBlocksDestructiveAction()) {
            ESP_LOGW(TAG, "WLAN recovery restart skipped — OTA in progress");
            break;
        }
        ESP_LOGW(TAG, "WLAN recovery action=Restart downFor=%lu ms otaBlock=%d restarts=%u", downFor, otaBlock ? 1 : 0,
                 static_cast<unsigned>(restartsUsed));
        // Note rec_rst only after a successful claim — ESP.restart() does not return (BUG-NET-05).
        (void)wlanControlledRestart("recovery-prolonged-outage", recoveryNoteRestart);
        break;
    }
}
