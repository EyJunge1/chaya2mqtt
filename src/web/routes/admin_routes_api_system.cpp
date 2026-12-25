#include <Arduino.h>

#include "../admin_globals.hpp"
#include "admin_routes_api_internal.hpp"

#include "async/event_types.hpp"
#include "async/system_lifecycle.hpp"
#include "async/system_shutdown_pure.hpp"
#include "async/task_handles.hpp"
#include "battery/battery.hpp"
#include "battery/battery_pure.hpp"
#include "mqtt/config.hpp"
#include "ota/ota.hpp"
#include "util/log_tag.hpp"
#include "web/admin.hpp"
#include "web/admin_restart_pure.hpp"
#include <ESPAsyncWebServer.h>
#include <esp_log.h>

DEFINE_LOG_TAG("WEBAPI");

void handleApiRebootPost(AsyncWebServerRequest *req, JsonVariant &json) {
    if (!adminJsonRequireObject(req, json)) {
        return;
    }
    if (g_systemShutdownInProgress.load(std::memory_order_acquire) || g_factoryResetQueued.load(std::memory_order_acquire)) {
        sendErr(req, 503, "shutdown");
        return;
    }
    if (webAdminRestartBlocked(otaBlocksDestructiveAction(), mqttCfgApplyPending(),
                               g_webAdminSettingsApplyPending.load(std::memory_order_acquire), webAdminMqttApplyUnqueued(),
                               g_webAdminApplyInFlight.load(std::memory_order_acquire) > 0U)) {
        sendErr(req, 503, "busy");
        return;
    }
    ESP_LOGI(TAG, "API reboot requested");
    g_webAdminRebootRequested.store(true, std::memory_order_release);
    sendOk(req, 200, "rebooting");
}

void handleApiResetPost(AsyncWebServerRequest *req, NetCmd cmd, const char *message) {
    const bool shutdown = g_systemShutdownInProgress.load(std::memory_order_acquire);
    const bool factoryQueued = g_factoryResetQueued.load(std::memory_order_acquire);
    const bool restartBlocked = webAdminRestartBlocked(
        otaBlocksDestructiveAction(), mqttCfgApplyPending(), g_webAdminSettingsApplyPending.load(std::memory_order_acquire),
        webAdminMqttApplyUnqueued(), g_webAdminApplyInFlight.load(std::memory_order_acquire) > 0U);
    const bool rebootReq = g_webAdminRebootRequested.load(std::memory_order_acquire);
    const bool wifiReconnectReq = g_webAdminWifiReconnectRequested.load(std::memory_order_acquire);
    if (factoryResetHttpBlocked(shutdown, factoryQueued, restartBlocked, rebootReq, wifiReconnectReq)) {
        sendErr(req, 503, shutdown || factoryQueued ? "shutdown" : "busy");
        return;
    }
    if (const int pct = batteryPercent(); batteryCriticalLow(pct)) {
        sendErr(req, 503, pct < 0 ? "battery_unavailable" : "battery");
        return;
    }
    bool expected = false;
    if (!g_factoryResetQueued.compare_exchange_strong(expected, true, std::memory_order_acq_rel, std::memory_order_acquire)) {
        sendErr(req, 503, "shutdown");
        return;
    }
    if (!netCmdTrySend(cmd)) {
        g_factoryResetQueued.store(false, std::memory_order_release);
        sendErr(req, 503, g_netCmdQueue == nullptr ? "unavailable" : "queue_full");
        return;
    }
    ESP_LOGW(TAG, "API reset queued: %s", message != nullptr ? message : "?");
    sendOk(req, 202, message);
}

void adminRoutesRegisterApiSystem(AsyncWebServer &ws) {
    adminAddJsonPost(ws, "/api/reboot", handleApiRebootPost, ApiGuard::Sta);
    adminAddJsonPost(
        ws, "/api/factory-reset",
        [](AsyncWebServerRequest *rq, JsonVariant &json) {
            if (!adminJsonRequireObject(rq, json)) {
                return;
            }
            handleApiResetPost(rq, NetCmd::FactoryResetRequested, "factory_reset");
        },
        ApiGuard::Sta);
}
