#include "wlan.hpp"

#include "test.hpp"
#include "wlan_config.hpp"
#include "wlan_event_pure.hpp"
#include "wlan_internal.hpp"

#include "ota/ota.hpp"

#include "util/log_tag.hpp"

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiType.h>
#include <algorithm>
#include <esp_log.h>
#include <esp_wifi.h>
#include <ranges>
#include <span>

DEFINE_LOG_TAG("WIFI");

void wlanRequestWifiScanRefresh() {
    s_wifiScanFailed.store(false, std::memory_order_release);
    s_wifiScanHasValidCache.store(false, std::memory_order_release);
    s_wifiScanKick.store(true, std::memory_order_release);
}

// Protected by the WiFi API mutex. Arduino owns the results until scanComplete().
static bool s_scanDiscardPending = false;

void wifiScanStopForEpdLocked() {
    if (s_scanDiscardPending || !s_wifiScanInProgress.load(std::memory_order_acquire)) {
        return;
    }
    (void)esp_wifi_scan_stop();
    s_scanDiscardPending = true;
    // Preserve the user's request; restart after the EPD window closes.
    s_wifiScanKick.store(true, std::memory_order_release);
    ESP_LOGI(TAG, "WLAN scan paused for EPD refresh");
}

WlanWifiScanStatus wlanWifiScanStatus() {
    if (s_wifiScanInProgress.load(std::memory_order_acquire) || s_wifiScanKick.load(std::memory_order_acquire)) {
        return WlanWifiScanStatus::Pending;
    }
    if (s_wifiScanHasValidCache.load(std::memory_order_acquire)) {
        return WlanWifiScanStatus::Ready;
    }
    if (s_wifiScanFailed.load(std::memory_order_acquire)) {
        return WlanWifiScanStatus::Failed;
    }
    return WlanWifiScanStatus::Idle;
}

size_t wlanWifiScanCopySnapshot(WlanScanRow *out, size_t maxRows) {
    if (out == nullptr || maxRows == 0U) {
        return 0;
    }
    portENTER_CRITICAL(&s_wifiScanCacheMux);
    const size_t n = std::min(maxRows, s_wifiScanCacheCount);
    for (auto &&[i, row] : std::views::enumerate(std::span{s_wifiScanCache, n})) {
        out[i] = row;
    }
    portEXIT_CRITICAL(&s_wifiScanCacheMux);
    return n;
}

void wifiScanServiceOnMainTask() {
    wlanWifiApiLock();
    // Recheck under the WiFi mutex: the display task may have opened the EPD
    // window after wlanLoop() took its initial state snapshot.
    if (s_epdRefreshActive.load(std::memory_order_acquire)) {
        wlanWifiApiUnlock();
        return;
    }
    if (s_scanDiscardPending) {
        if (WiFi.scanComplete() == WIFI_SCAN_RUNNING) {
            wlanWifiApiUnlock();
            return;
        }
        WiFi.scanDelete();
        s_scanDiscardPending = false;
        s_wifiScanInProgress.store(false, std::memory_order_release);
    }
    const bool inProgress = s_wifiScanInProgress.load(std::memory_order_acquire);
    if (wifiScanServiceMayStartKick(inProgress) && s_wifiScanKick.exchange(false, std::memory_order_acq_rel)) {
        const unsigned long nowMs = millis();
        const unsigned long nextAllowed = s_wifiScanNextAllowedMs.load(std::memory_order_relaxed);
        if (wlanMsBeforeDeadline(nowMs, nextAllowed, std::max(kWifiScanAfterGotIpCooldownMs, kWifiScanFailBackoffMs))) {
            s_wifiScanKick.store(true, std::memory_order_release);
            wlanWifiApiUnlock();
            return;
        }
        // Lock-free test flag: no g_wifiTestMutex under g_wifiApiMutex (RC-NET-04).
        if (wifiScanServiceShouldDeferKick(wlanWifiConnectionTestOwnsRadio(), otaBlocksDestructiveAction())) {
            s_wifiScanKick.store(true, std::memory_order_release);
            wlanWifiApiUnlock();
            ESP_LOGD(TAG, "WLAN scan deferred (connection test or OTA)");
            return;
        }
        WiFi.scanDelete();
        s_wifiScanInProgress.store(true, std::memory_order_release);
        s_wifiScanHasValidCache.store(false, std::memory_order_release);
        ESP_LOGI(TAG, "WLAN scan started");
        // 120 ms/channel keeps a full 2.4 GHz sweep inside the UI poll window.
        WiFi.scanNetworks(true, false, false, 120, 0, nullptr, nullptr);
    }

    if (!s_wifiScanInProgress.load(std::memory_order_acquire)) {
        wlanWifiApiUnlock();
        return;
    }

    const int16_t n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING) {
        wlanWifiApiUnlock();
        return;
    }
    if (n < 0) {
        ESP_LOGW(TAG, "WLAN scan failed");
        WiFi.scanDelete();
        s_wifiScanInProgress.store(false, std::memory_order_release);
        s_wifiScanHasValidCache.store(false, std::memory_order_release);
        s_wifiScanFailed.store(true, std::memory_order_release);
        s_wifiScanNextAllowedMs.store(millis() + kWifiScanFailBackoffMs, std::memory_order_relaxed);
        wlanWifiApiUnlock();
        return;
    }

    const size_t usable = std::min(static_cast<size_t>(n), kWlanWifiScanCacheMaxRows);
    // Arduino's scan-done callback already consumed the IDF records.
    size_t rowCount = 0;
    for (size_t i = 0; i < usable; ++i) {
        const auto *rec = static_cast<const wifi_ap_record_t *>(WiFi.getScanInfoByIndex(static_cast<int>(i)));
        if (rec == nullptr) {
            continue;
        }
        auto &row = s_wifiScanRowWork[rowCount++];
        row.rssi = rec->rssi;
        row.open = rec->authmode == WIFI_AUTH_OPEN;
        strlcpy(row.ssid, reinterpret_cast<const char *>(rec->ssid), sizeof(row.ssid));
    }
    portENTER_CRITICAL(&s_wifiScanCacheMux);
    s_wifiScanCacheCount = rowCount;
    for (auto &&[i, row] : std::views::enumerate(std::span{s_wifiScanRowWork, rowCount})) {
        s_wifiScanCache[i] = row;
    }
    portEXIT_CRITICAL(&s_wifiScanCacheMux);
    WiFi.scanDelete();
    s_wifiScanInProgress.store(false, std::memory_order_release);
    s_wifiScanFailed.store(false, std::memory_order_release);
    s_wifiScanHasValidCache.store(true, std::memory_order_release);
    ESP_LOGI(TAG, "WLAN scan done, %u AP(s)", static_cast<unsigned>(rowCount));
    wlanWifiApiUnlock();
}
