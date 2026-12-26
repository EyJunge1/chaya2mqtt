#include "mqtt.hpp"

#include "mqtt_internal.hpp"

#include "async/system_lifecycle.hpp"
#include "backoff.hpp"
#include "config.hpp"
#include "wifi/wlan.hpp"

#include <Arduino.h>

#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <mqtt_client.h>

#include "util/log_tag.hpp"

DEFINE_LOG_TAG("MQTT");

unsigned long mqttConnectPrecheckDeferMs() {
    const bool brokerOk = mqttCfgIsBrokerConfigured();
    const bool wifiOk = wlanStaConnectedOk();
    const bool stableOk = wlanStaStableForMqtt();
    const bool ntpOk = wlanNtpSynced();
    const unsigned long defer = mqttConnectPrecheckDeferMsPure(brokerOk, wifiOk, stableOk, ntpOk);
    if (!brokerOk) {
        ESP_LOGW(TAG, "No MQTT broker configured — use setup AP or /mqtt on the provisioning network");
    } else if (!wifiOk) {
        ESP_LOGD(TAG, "WiFi not connected, deferring MQTT attempt");
    } else if (!stableOk) {
        ESP_LOGD(TAG, "WiFi not stable yet after GOT_IP, deferring MQTT attempt");
    } else if (!ntpOk) {
        ESP_LOGI(TAG, "NTP not synced — deferring MQTT/TLS (retry in %lu ms)", static_cast<unsigned long>(kMqttNtpRetryMs));
    }
    return defer;
}

bool mqttDisconnect() { return mqttKillClient(); }

void mqttRequestKillClientDeferred() { s_mqttKillCoalesce.store(true, std::memory_order_release); }

bool mqttSetup() {
    ESP_LOGI(TAG, "MQTT setup (kill+reset backoff)");
    const bool killed = mqttKillClient();
    if (!killed) {
        return false;
    }
    portENTER_CRITICAL(&s_mqttBackoffMux);
    lastMqttAttemptAt = 0;
    mqttBackoffMs = 0;
    mqttCurrentBackoffMs = kMqttBackoffInitialMs;
    portEXIT_CRITICAL(&s_mqttBackoffMux);
    return true;
}

bool mqttIsConnected() { return s_connected.load(std::memory_order_acquire); }

// Owned exclusively by the network task, not by asynchronous MQTT callbacks.
static bool s_handshakeAwake = false;

static void mqttRestoreModemSleep() {
    if (s_handshakeAwake &&
        !mqttKeepHandshakeAwake(s_connectPending.load(std::memory_order_acquire), mqttIsConnected(), wlanStaConnectedOk(),
                                g_systemShutdownInProgress.load(std::memory_order_acquire)) &&
        wlanSetMqttHandshakeAwake(false)) {
        s_handshakeAwake = false;
    }
}

static void mqttLoopTryReconnect(MqttConfig &loopCfg) {
    bool backoffElapsed = false;
    portENTER_CRITICAL(&s_mqttBackoffMux);
    if (s_connectPending.load(std::memory_order_acquire) || mqttIsConnected()) {
        portEXIT_CRITICAL(&s_mqttBackoffMux);
        return;
    }
    const unsigned long now = millis();
    backoffElapsed = mqttBackoffMs == 0UL || ((now - lastMqttAttemptAt) >= mqttBackoffMs);
    if (backoffElapsed) {
        lastMqttAttemptAt = now;
    }
    portEXIT_CRITICAL(&s_mqttBackoffMux);

    if (!backoffElapsed) {
        unsigned long remMs = 0;
        unsigned long periodMs = 0;
        portENTER_CRITICAL(&s_mqttBackoffMux);
        periodMs = mqttBackoffMs;
        if (mqttBackoffMs > 0U) {
            const unsigned long elapsed = now - lastMqttAttemptAt;
            remMs = (elapsed < mqttBackoffMs) ? (mqttBackoffMs - elapsed) : 0UL;
        }
        portEXIT_CRITICAL(&s_mqttBackoffMux);
        (void)remMs;
        (void)periodMs;
        ESP_LOGD(TAG, "Reconnect backoff: %lu ms remaining (period %lu ms)", remMs, periodMs);
        return;
    }

    const unsigned long deferMs = mqttConnectPrecheckDeferMs();
    if (deferMs != 0U) {
        portENTER_CRITICAL(&s_mqttBackoffMux);
        mqttBackoffMs = deferMs;
        portEXIT_CRITICAL(&s_mqttBackoffMux);
        ESP_LOGD(TAG, "MQTT connect deferred by precheck (%lu ms)", deferMs);
        return;
    }

    portENTER_CRITICAL(&s_mqttBackoffMux);
    mqttBackoffMs = 0;
    portEXIT_CRITICAL(&s_mqttBackoffMux);

    ESP_LOGI(TAG, "MQTT start… server %s:%u", loopCfg.server, static_cast<unsigned>(loopCfg.port));

    if (!mqttEnsureClientAllocated()) {
        applyDisconnectFailureBackoff(/*wifiSuspect=*/!wlanStaConnectedOk());
        return;
    }

    if (g_systemShutdownInProgress.load(std::memory_order_acquire) || !wlanSetMqttHandshakeAwake(true)) {
        mqttPostponeConnect(kMqttNtpRetryMs);
        return;
    }
    s_handshakeAwake = true;
    if (!mqttClientLock()) {
        ESP_LOGW(TAG, "MQTT start skipped: mutex timeout");
        applyDisconnectFailureBackoff(/*wifiSuspect=*/!wlanStaConnectedOk());
        return;
    }
    // The display or shutdown task may have taken ownership during the mutex wait.
    if (wlanEpdRefreshActive() || g_systemShutdownInProgress.load(std::memory_order_acquire) || !wlanStaConnectedOk()) {
        mqttClientUnlock();
        return;
    }
    s_connectPending.store(true, std::memory_order_release);
    esp_err_t sr = ESP_FAIL;
    const esp_mqtt_client_handle_t cli = s_client.load(std::memory_order_acquire);
    if (cli != nullptr) {
        // Prefer reconnect on an existing handle after unintentional disconnect (PERF-02).
        sr = esp_mqtt_client_reconnect(cli);
        if (sr != ESP_OK) {
            sr = esp_mqtt_client_start(cli);
        }
    }
    mqttClientUnlock();

    if (sr != ESP_OK) {
        ESP_LOGE(TAG, "esp_mqtt_client_start/reconnect failed: %s", esp_err_to_name(sr));
        s_connectPending.store(false, std::memory_order_release);
        applyDisconnectFailureBackoff(/*wifiSuspect=*/!wlanStaConnectedOk());
        mqttKillClient();
    }
}

void mqttLoop() {
    mqttRestoreModemSleep();
    if (wlanEpdRefreshActive() || g_systemShutdownInProgress.load(std::memory_order_acquire)) {
        // Keep kill/reconnect work pending; network task must stay short for TWDT.
        return;
    }

    mqttServicePublishAckTimeout();

    if (s_mqttKillCoalesce.exchange(false, std::memory_order_acq_rel)) {
        mqttKillClient();
        mqttRestoreModemSleep();
    }

    static MqttConfig s_loopCfg{};
    static bool s_haveOfflineSnap = false;
    const bool connectedEarly = mqttIsConnected();
    const bool dirty = mqttCfgConsumeDirtySnapshotNeeded();
    // PERF-05: while offline, snapshot only on first entry or dirty config.
    if (dirty || (!connectedEarly && !s_haveOfflineSnap)) {
        mqttCfgSnapshot(&s_loopCfg);
        if (!connectedEarly) {
            s_haveOfflineSnap = true;
        }
    }
    if (connectedEarly) {
        s_haveOfflineSnap = false;
    }

    if (s_loopCfg.server[0] == '\0') {
        if (!mqttClientLockTimed()) {
            return;
        }
        const bool hasClient = s_client.load(std::memory_order_acquire) != nullptr;
        mqttClientUnlock();
        if (hasClient || s_connectPending.load(std::memory_order_acquire)) {
            ESP_LOGW(TAG, "MQTT broker not configured — stopping client");
            mqttKillClient();
        }
        return;
    }

    mqttLoopTryReconnect(s_loopCfg);
    mqttRestoreModemSleep();
}

void mqttPostponeConnect(unsigned long delayMs) {
    portENTER_CRITICAL(&s_mqttBackoffMux);
    lastMqttAttemptAt = millis();
    mqttBackoffMs = delayMs;
    portEXIT_CRITICAL(&s_mqttBackoffMux);
}
