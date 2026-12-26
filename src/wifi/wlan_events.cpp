#include "wlan_config.hpp"
#include "wlan_event_pure.hpp"
#include "wlan_internal.hpp"
#include "wlan_soft_reconnect.hpp"

#include "async/event_types.hpp"
#include "async/sse_dirty.hpp"
#include "async/task_handles.hpp"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#include "util/log_tag.hpp"

DEFINE_LOG_TAG("WIFI");

static void queueWifiReconnect() {
    // RC-NET-01: enqueue only on false→true. Failed send keeps the flag; wlanLoop drains.
    const bool wasPending = s_staReconnectWorkPending.exchange(true, std::memory_order_acq_rel);
    if (!wlanNetCmdShouldEnqueue(wasPending)) {
        return;
    }
    if (!netCmdTrySend(NetCmd::WifiReconnect)) {
        ESP_LOGD(TAG, "netCmd queue full (WifiReconnect) — coalesced");
    }
}

static void queueWifiGotIp() {
    const bool wasPending = s_staGotIpWorkPending.exchange(true, std::memory_order_acq_rel);
    if (!wlanNetCmdShouldEnqueue(wasPending)) {
        return;
    }
    if (!netCmdTrySend(NetCmd::WifiGotIp)) {
        ESP_LOGD(TAG, "netCmd queue full (WifiGotIp) — coalesced");
    }
}

void wlanHandleStaReconnectNetCmd() {
    if (!s_staReconnectWorkPending.exchange(false, std::memory_order_acq_rel)) {
        return;
    }
    if (g_apMode.load(std::memory_order_relaxed)) {
        return;
    }
    if (s_epdRefreshActive.load(std::memory_order_acquire)) {
        // Keep the request alive; wlanEndLowInterferenceForEpd() re-wakes the network task.
        s_staReconnectWorkPending.store(true, std::memory_order_release);
        ESP_LOGD(TAG, "WLAN reconnect deferred (EPD refresh)");
        return;
    }
    if (s_wifiScanInProgress.load(std::memory_order_acquire)) {
        // STAB-07: do not escalate soft→force while an admin scan is active.
        s_staReconnectWorkPending.store(true, std::memory_order_release);
        ESP_LOGD(TAG, "WLAN reconnect deferred (scan in progress)");
        return;
    }
    const unsigned long nowMs = millis();
    const unsigned long nextAllowed = s_wifiReconnectNextAllowedMs.load(std::memory_order_relaxed);
    if (wlanMsBeforeDeadline(nowMs, nextAllowed)) {
        // Keep the coalesced request alive; wlanLoop() retries when the backoff expires.
        s_staReconnectWorkPending.store(true, std::memory_order_release);
        ESP_LOGD(TAG, "WLAN reconnect skipped (backoff)");
        return;
    }

    const uint32_t fails = s_wifiReconnectFailCount.load(std::memory_order_relaxed);
#if defined(CORE_DEBUG_LEVEL) && CORE_DEBUG_LEVEL >= 2
    const uint8_t reason = s_lastStaDisconnectReason.load(std::memory_order_relaxed);
#endif

    bool countFail = true;
    if (wlanSoftReconnectShouldForce(fails, kWifiSoftReconnectAttemptsBeforeForce)) {
        ESP_LOGW(TAG, "WLAN soft reconnect exhausted (fails=%u reason=%u) — force reassoc", static_cast<unsigned>(fails),
                 static_cast<unsigned>(reason));
        const WlanForceReassocResult forceResult = wlanForceStaReassoc("event-escalate");
        if (wlanForceCallerShouldUndo(forceResult)) {
            s_staReconnectWorkPending.store(true, std::memory_order_release);
            return;
        }
        countFail = wlanForceCallerShouldCountFail(forceResult);
        if (!countFail && forceResult != WlanForceReassocResult::SoftAttempted) {
            return;
        }
    } else {
        ESP_LOGW(TAG, "WLAN disconnected, soft reconnect (fails=%u reason=%u)...", static_cast<unsigned>(fails),
                 static_cast<unsigned>(reason));
        wlanWifiApiLock();
        if (wlanEpdRefreshActive()) {
            wlanWifiApiUnlock();
            s_staReconnectWorkPending.store(true, std::memory_order_release);
            return;
        }
        const bool connected = WiFi.status() == WL_CONNECTED && WiFi.localIP()[0] != 0;
        if (connected) {
            wlanWifiApiUnlock();
            ESP_LOGD(TAG, "Stale WLAN reconnect skipped: STA already connected");
            return;
        }
        const wifi_mode_t mode = WiFi.getMode();
        if (mode == WIFI_STA || mode == WIFI_AP_STA) {
            // Soft path: STA.connect() does not disconnect if already associated.
            // Skip-above already requires WL_CONNECTED + IP (L2-only is not enough).
            if (!WiFi.STA.connect()) {
                ESP_LOGD(TAG, "WiFi.STA.connect() failed");
            }
        }
        wlanWifiApiUnlock();
    }

    if (countFail) {
        s_wifiReconnectFailCount.fetch_add(1, std::memory_order_relaxed);
    }
    s_wifiReconnectNextAllowedMs.store(wlanReconnectDeadline(nowMs, fails), std::memory_order_relaxed);
    if (!countFail && !wlanStaConnectedOk()) {
        s_staReconnectWorkPending.store(true, std::memory_order_release);
    }
}

void wifiStationEvent(arduino_event_id_t event, arduino_event_info_t info) {
    switch (event) {
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED: {
        s_staLastGotIpWallMs.store(0UL, std::memory_order_relaxed);
        wlanNoteStaLinkDown();
        sseMarkDirty(kSseWifi);
        if (g_apMode.load(std::memory_order_relaxed)) {
            return;
        }
        const uint8_t reason = info.wifi_sta_disconnected.reason;
        s_lastStaDisconnectReason.store(reason, std::memory_order_relaxed);
#if defined(CORE_DEBUG_LEVEL) && CORE_DEBUG_LEVEL >= 2
        const uint8_t *bssid = info.wifi_sta_disconnected.bssid;
#endif
        ESP_LOGW(TAG,
                 "STA_DISCONNECTED reason=%u ssid='%.32s' rssi=%d "
                 "bssid=%02x:%02x:%02x:%02x:%02x:%02x",
                 static_cast<unsigned>(reason), reinterpret_cast<const char *>(info.wifi_sta_disconnected.ssid),
                 static_cast<int>(info.wifi_sta_disconnected.rssi), bssid[0], bssid[1], bssid[2], bssid[3], bssid[4], bssid[5]);
        if (!s_wifiSetupComplete.load(std::memory_order_acquire)) {
            break;
        }
        queueWifiReconnect();
        break;
    }
    case ARDUINO_EVENT_WIFI_STA_LOST_IP: {
        s_staLastGotIpWallMs.store(0UL, std::memory_order_relaxed);
        wlanNoteStaLinkDown();
        sseMarkDirty(kSseWifi);
        if (g_apMode.load(std::memory_order_relaxed)) {
            return;
        }
        // Synthetic reason: treat like disconnect for recovery / escalate path.
        s_lastStaDisconnectReason.store(200U, std::memory_order_relaxed);
        ESP_LOGW(TAG, "STA_LOST_IP — queue reconnect");
        if (!s_wifiSetupComplete.load(std::memory_order_acquire)) {
            break;
        }
        queueWifiReconnect();
        break;
    }
    case ARDUINO_EVENT_WIFI_STA_GOT_IP: {
        ESP_LOGD(TAG, "GOT_IP callback core=%d", static_cast<int>(xPortGetCoreID()));
        s_staLastGotIpWallMs.store(millis(), std::memory_order_relaxed);
        wlanNoteStaGotIpv4(info.got_ip.ip_info.ip.addr);
        sseMarkDirty(kSseWifi);
        if (g_apMode.load(std::memory_order_relaxed)) {
            return;
        }
        s_wifiReconnectFailCount.store(0U, std::memory_order_relaxed);
        s_wifiReconnectNextAllowedMs.store(0UL, std::memory_order_relaxed);
        s_lastStaDisconnectReason.store(0U, std::memory_order_relaxed);
        s_staReconnectWorkPending.store(false, std::memory_order_release);
        // STAB-07: cool down STA scans after (re)association.
        s_wifiScanNextAllowedMs.store(millis() + kWifiScanAfterGotIpCooldownMs, std::memory_order_relaxed);
        queueWifiGotIp();
        break;
    }
    default:
        break;
    }
}
