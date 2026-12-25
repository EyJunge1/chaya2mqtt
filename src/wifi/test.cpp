#include "test.hpp"

#include "util/ip_format.hpp"

#include "async/task_handles.hpp"
#include "constants.hpp"
#include "diag/task_watchdog.hpp"
#include "identity/device_identity.hpp"
#include "wlan.hpp"
#include "wlan_internal.hpp"

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiType.h>
#include <atomic>
#include <cstring>
#include <esp_log.h>

#include "util/log_tag.hpp"

DEFINE_LOG_TAG("WIFI_TST");

// STA join test in AP mode before NVS commit.

static constexpr unsigned long kWifiConnectionTestTimeoutMs = 15000UL;
static constexpr unsigned long kWifiConnectionTestBeginWaitMs = 30000UL;

static WlanConfig s_wifiConnTestCfg{};
static unsigned long s_wifiConnTestStartMs = 0;
static WlanWifiConnectionTestState s_wifiConnTestState = WlanWifiConnectionTestState::Idle;
static std::atomic<bool> s_wifiConnTestBusy{false};
// Testing + begin-pending: HTTP queued start; WiFi.begin runs in the service loop.
static bool s_wifiConnTestBeginPending = false;
// Disconnect requested; WiFi.disconnect runs in the service loop only.
static bool s_wifiConnTestAbortPending = false;
// Bumped on abort/reset so an in-flight WiFi.begin can be discarded.
static uint32_t s_wifiConnTestEpoch = 0;
static bool s_wifiConnTestSaving = false;

static inline void wifiTestLock() {
    if (g_wifiTestMutex != nullptr) {
        xSemaphoreTake(g_wifiTestMutex, portMAX_DELAY);
    }
}

static inline void wifiTestUnlock() {
    if (g_wifiTestMutex != nullptr) {
        xSemaphoreGive(g_wifiTestMutex);
    }
}

static void wifiConnTestSetStateLocked(WlanWifiConnectionTestState st) {
    s_wifiConnTestState = st;
    s_wifiConnTestBusy.store(wlanWifiTestOwnsRadio(st), std::memory_order_release);
}

static void disconnectStaIfaceKeepSoftAp() {
    // Disconnect STA only; do not touch NVS. Caller is the network task.
    wlanWifiApiLock();
    if (WiFi.getMode() == WIFI_AP_STA || WiFi.getMode() == WIFI_STA) {
        WiFi.disconnect(false, false);
    }
    wlanWifiApiUnlock();
}

static void wifiConnTestResetToIdleLocked() {
    wlanConfigClear(&s_wifiConnTestCfg);
    s_wifiConnTestStartMs = 0;
    wifiConnTestSetStateLocked(WlanWifiConnectionTestState::Idle);
    s_wifiConnTestBeginPending = false;
    s_wifiConnTestEpoch += 1U;
}

static bool wifiConnTestRfMayBeUpLocked() {
    return (s_wifiConnTestState == WlanWifiConnectionTestState::Testing && !s_wifiConnTestBeginPending) ||
           (s_wifiConnTestState == WlanWifiConnectionTestState::Ok);
}

static void wifiConnTestIssueBegin(const WlanConfig &cfg) {
    // Hostname (NVS / g_nvsMutex) before g_wifiApiMutex — same order as wlan_boot / force (RC-NET-09).
    char staHostname[kDeviceStaHostnameBufLen]{};
    if (!buildDeviceStaHostname(staHostname, sizeof(staHostname))) {
        strlcpy(staHostname, kDeviceHostname, sizeof(staHostname));
        ESP_LOGE(TAG, "Device ID unavailable; using non-unique STA hostname");
    }
    wlanWifiApiLock();
    if (WiFi.getMode() != WIFI_AP_STA && WiFi.getMode() != WIFI_AP) {
        ESP_LOGW(TAG, "wlanStartWifiConnectionTest: unexpected WiFi mode");
    }

    WiFi.persistent(false);
    WiFi.setAutoReconnect(false);
    WiFi.setHostname(staHostname);
    if (!wlanApplyStaIpConfigLocked(cfg)) {
        ESP_LOGW(TAG, "WiFi.config failed during test — falling back to DHCP");
        WiFi.config(INADDR_NONE, INADDR_NONE, INADDR_NONE, INADDR_NONE);
    }
    WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
    WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
    if (cfg.ntp1[0] == '\0') {
        wlanEnableDhcpNtpRequest();
    }
    chayaTaskWatchdogUnsubscribe(TAG);
    WiFi.begin(cfg.ssid, cfg.pass);
    chayaTaskWatchdogSubscribe(TAG);
    wlanWifiApiUnlock();
}

void wifiConnectionTestServiceLoop() {
    wifiTestLock();
    if (s_wifiConnTestAbortPending) {
        s_wifiConnTestAbortPending = false;
        wifiTestUnlock();
        disconnectStaIfaceKeepSoftAp();
        wifiTestLock();
    }
    if (s_wifiConnTestBeginPending) {
        if (s_wifiScanInProgress.load(std::memory_order_acquire) || wlanEpdRefreshActive()) {
            const unsigned long started = s_wifiConnTestStartMs;
            if ((millis() - started) > kWifiConnectionTestBeginWaitMs) {
                s_wifiConnTestBeginPending = false;
                wifiConnTestSetStateLocked(WlanWifiConnectionTestState::Fail);
                wifiTestUnlock();
                ESP_LOGW(TAG, "WLAN connection test timeout waiting for scan/EPD");
                return;
            }
            wifiTestUnlock();
            return;
        }
        if (s_wifiConnTestState != WlanWifiConnectionTestState::Testing) {
            s_wifiConnTestBeginPending = false;
            wifiTestUnlock();
            return;
        }
        const WlanConfig cfg = s_wifiConnTestCfg;
        const uint32_t epoch = s_wifiConnTestEpoch;
        s_wifiConnTestBeginPending = false;
        s_wifiConnTestStartMs = millis();
        wifiTestUnlock();
        wifiConnTestIssueBegin(cfg);
        wifiTestLock();
        if (s_wifiConnTestEpoch != epoch || s_wifiConnTestState != WlanWifiConnectionTestState::Testing) {
            wifiTestUnlock();
            disconnectStaIfaceKeepSoftAp();
            return;
        }
        wifiTestUnlock();
        ESP_LOGI(TAG, "WLAN connection test started for SSID \"%s\" (%s)", cfg.ssid,
                 cfg.mode == WlanIpMode::Static ? "static" : "dhcp");
        return;
    }
    if (s_wifiConnTestState != WlanWifiConnectionTestState::Testing) {
        wifiTestUnlock();
        return;
    }
    wlanWifiApiLock();
    const wl_status_t wst = WiFi.status();
    const bool haveIp = (wst == WL_CONNECTED && WiFi.localIP()[0] != 0);
    char ipStr[16]{};
    if (haveIp) {
        formatIpv4ToBuf(WiFi.localIP(), ipStr, sizeof(ipStr));
    }
    wlanWifiApiUnlock();
    if (haveIp) {
        wifiConnTestSetStateLocked(WlanWifiConnectionTestState::Ok);
        wifiTestUnlock();
        ESP_LOGI(TAG, "WLAN connection test OK, IP %s", ipStr);
        // NVS save happens at POST /wifi-connect-commit.
        return;
    }
    // Fail fast on definitive WiFi status.
    if (wst == WL_NO_SSID_AVAIL || wst == WL_CONNECT_FAILED || wst == WL_CONNECTION_LOST) {
        wifiConnTestSetStateLocked(WlanWifiConnectionTestState::Fail);
        wifiTestUnlock();
        disconnectStaIfaceKeepSoftAp();
        ESP_LOGW(TAG, "WLAN connection test failed (status=%d)", static_cast<int>(wst));
        return;
    }
    const unsigned long started = s_wifiConnTestStartMs;
    if (millis() - started > kWifiConnectionTestTimeoutMs) {
        wifiConnTestSetStateLocked(WlanWifiConnectionTestState::Fail);
        wifiTestUnlock();
        disconnectStaIfaceKeepSoftAp();
        ESP_LOGW(TAG, "WLAN connection test timeout");
        return;
    }
    wifiTestUnlock();
}

bool wlanWifiConnectionTestSsidSnapshot(char *outSsid, size_t maxLen) {
    if (outSsid == nullptr || maxLen == 0U) {
        return false;
    }
    wifiTestLock();
    const WlanWifiConnectionTestState st = s_wifiConnTestState;
    if (st == WlanWifiConnectionTestState::Idle) {
        wifiTestUnlock();
        outSsid[0] = '\0';
        return false;
    }
    strlcpy(outSsid, s_wifiConnTestCfg.ssid, maxLen);
    wifiTestUnlock();
    return true;
}

WlanWifiConnectionTestState wlanGetWifiConnectionTestState() {
    wifiTestLock();
    const WlanWifiConnectionTestState st = s_wifiConnTestState;
    wifiTestUnlock();
    return st;
}

bool wlanWifiConnectionTestOwnsRadio() { return s_wifiConnTestBusy.load(std::memory_order_acquire); }

void wlanAbortWifiConnectionTest() {
    wifiTestLock();
    if (s_wifiConnTestState == WlanWifiConnectionTestState::Idle && !s_wifiConnTestBeginPending) {
        wifiTestUnlock();
        return;
    }
    if (wifiConnTestRfMayBeUpLocked()) {
        s_wifiConnTestAbortPending = true;
    }
    wifiConnTestResetToIdleLocked();
    wifiTestUnlock();
}

static bool wifiConnTestQueueLocked(const WlanConfig &cfg) {
    if (s_wifiConnTestSaving || wlanEpdRefreshActive() || s_wifiScanInProgress.load(std::memory_order_acquire)) {
        return false;
    }
    if (wifiConnTestRfMayBeUpLocked()) {
        s_wifiConnTestAbortPending = true;
    }
    ++s_wifiConnTestEpoch;
    s_wifiConnTestCfg = cfg;
    s_wifiConnTestStartMs = millis();
    wifiConnTestSetStateLocked(WlanWifiConnectionTestState::Testing);
    s_wifiConnTestBeginPending = true;
    return true;
}

bool wlanRetryWifiConnectionTest() {
    wifiTestLock();
    const bool queued = configIsApMode() && s_wifiConnTestState == WlanWifiConnectionTestState::Fail &&
                        s_wifiConnTestCfg.ssid[0] != '\0' && wifiConnTestQueueLocked(s_wifiConnTestCfg);
    wifiTestUnlock();
    return queued;
}

bool wlanStartWifiConnectionTest(const WlanConfig &cfg) {
    if (!configIsApMode() || wlanConfigValidate(&cfg) != nullptr) {
        return false;
    }
    wifiTestLock();
    const bool queued = wifiConnTestQueueLocked(cfg);
    wifiTestUnlock();
    return queued;
}

bool wlanCommitWifiConnectionTest() {
    WlanConfig cfgCopy{};
    wifiTestLock();
    if (s_wifiConnTestSaving || s_wifiConnTestState != WlanWifiConnectionTestState::Ok) {
        wifiTestUnlock();
        return false;
    }
    const uint32_t epoch = s_wifiConnTestEpoch;
    cfgCopy = s_wifiConnTestCfg;
    wifiTestUnlock();
    // RC-NET-06: do not hold g_wifiTestMutex across IP probe / NVS (captive DNS + TWDT).
    char ipProbe[16]{};
    if (!wlanReadStaLocalIpForCommit(ipProbe, sizeof(ipProbe))) {
        ESP_LOGW(TAG, "WLAN commit refused: STA not connected");
        return false;
    }
    wifiTestLock();
    if (s_wifiConnTestSaving || s_wifiConnTestEpoch != epoch || s_wifiConnTestState != WlanWifiConnectionTestState::Ok) {
        wifiTestUnlock();
        return false;
    }
    // Reserve this generation without holding the test mutex during flash I/O.
    s_wifiConnTestSaving = true;
    wifiTestUnlock();
    const bool saved = wlanSaveConfigToNvs(cfgCopy);
    wifiTestLock();
    s_wifiConnTestSaving = false;
    if (saved && s_wifiConnTestEpoch == epoch) {
        s_wifiConnTestAbortPending = true;
        wifiConnTestResetToIdleLocked();
    }
    wifiTestUnlock();
    return saved;
}
