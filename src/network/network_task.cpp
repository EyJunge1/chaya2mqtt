#include "network_task.hpp"

#include "async/event_types.hpp"
#include "async/system_lifecycle.hpp"
#include "async/task_config.hpp"
#include "async/task_handles.hpp"
#include "async/web_server_hooks.hpp"

#include "config/app_config.hpp"
#include "display/display.hpp"
#include "mqtt/config.hpp"
#include "mqtt/mqtt.hpp"
#include "mqtt/mqtt_apply_pure.hpp"
#include "wifi/wlan.hpp"

#include "diag/stack_monitor.hpp"
#include "diag/task_watchdog.hpp"

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "util/log_tag.hpp"

DEFINE_LOG_TAG("NET");

// wlanLoop + mqttLoop (STA) + serialized admin net commands.

static bool s_mqttSettingsChangedDeferred = false;

static void mqttFinishSettingsApply() {
    mqttEndSettingsApply();
    if (!mqttCfgFinishApplyIfCurrent()) {
        s_mqttSettingsChangedDeferred = true;
    }
}

static void handleNetCommand(NetCmd cmd) {
    static const char *const kNetCmdNames[] = {
        "MqttSettingsChanged", "WifiGotIp", "WifiReconnect", "ChayaPublish", "FactoryResetRequested",
    };
    const unsigned idx = static_cast<unsigned>(cmd);
    ESP_LOGI(TAG, "netCmd=%s", idx < (sizeof(kNetCmdNames) / sizeof(kNetCmdNames[0])) ? kNetCmdNames[idx] : "?");
    switch (cmd) {
    case NetCmd::MqttSettingsChanged: {
        if (mqttSettingsApplyShouldDefer(wlanEpdRefreshActive(), g_factoryResetQueued.load(std::memory_order_acquire),
                                         g_systemShutdownInProgress.load(std::memory_order_acquire))) {
            ESP_LOGD(TAG, "MQTT settings apply deferred (epd/factory/shutdown)");
            s_mqttSettingsChangedDeferred = true;
            break;
        }
        ESP_LOGI(TAG, "MQTT settings apply: start");
        mqttBeginSettingsApply();
        if (!mqttCfgHasUnappliedPending()) {
            if (mqttSettingsApplyNothingPendingNeedsRetry(mqttKillClientPending())) {
                if (!mqttSettingsApplyShouldFinish(mqttSetup())) {
                    s_mqttSettingsChangedDeferred = true;
                    ESP_LOGW(TAG, "MQTT settings apply: kill still pending — keep publish blocked");
                    break;
                }
                mqttPostponeConnect(3000UL);
            }
            mqttFinishSettingsApply();
            ESP_LOGI(TAG, "MQTT settings apply: nothing pending");
            break;
        }
        if (!mqttSettingsApplyShouldFinish(mqttDisconnect())) {
            s_mqttSettingsChangedDeferred = true;
            ESP_LOGW(TAG, "MQTT settings apply: kill timeout — keep publish blocked");
            break;
        }
        chayaTaskWatchdogReset();
        mqttCfgApplyPendingToActive();
        if (mqttCfgMatchesNvs()) {
            mqttCfgSetNvsWriteFailed(false);
            if (!mqttSettingsApplyShouldFinish(mqttSetup())) {
                s_mqttSettingsChangedDeferred = true;
                ESP_LOGW(TAG, "MQTT settings apply: setup kill timeout — keep publish blocked");
                break;
            }
            mqttPostponeConnect(3000UL);
            mqttFinishSettingsApply();
            chayaTaskWatchdogReset();
            // Waiting title ↔ operational heart (view change; bypass Content coalesce).
            displaySetContentAllowed(!configIsApMode() && mqttCfgIsHeartReady());
            if (mqttCfgIsHeartReady()) {
                (void)displayRequest(DisplayMsg::Cmd::DrawHeart, DisplayRequestMode::BootIfChanged);
            } else {
                (void)displayRequest(DisplayMsg::Cmd::DrawSplash, DisplayRequestMode::BootIfChanged);
            }
            ESP_LOGI(TAG, "MQTT settings apply: done (matches NVS, postpone=3000)");
            break;
        }
        if (!saveMQTTConfig()) {
            ESP_LOGW(TAG, "MQTT settings: NVS save failed — keeping RAM config");
            mqttCfgSetNvsWriteFailed(true);
        } else {
            mqttCfgSetNvsWriteFailed(false);
        }
        chayaTaskWatchdogReset();
        if (!mqttSettingsApplyShouldFinish(mqttSetup())) {
            s_mqttSettingsChangedDeferred = true;
            ESP_LOGW(TAG, "MQTT settings apply: setup kill timeout — keep publish blocked");
            break;
        }
        mqttPostponeConnect(3000UL);
        mqttFinishSettingsApply();
        chayaTaskWatchdogReset();
        // Waiting title ↔ operational heart (view change; bypass Content coalesce).
        displaySetContentAllowed(!configIsApMode() && mqttCfgIsHeartReady());
        if (mqttCfgIsHeartReady()) {
            (void)displayRequest(DisplayMsg::Cmd::DrawHeart, DisplayRequestMode::BootIfChanged);
        } else {
            (void)displayRequest(DisplayMsg::Cmd::DrawSplash, DisplayRequestMode::BootIfChanged);
        }
        ESP_LOGI(TAG, "MQTT settings apply: done (saved, postpone=3000)");
        break;
    }
    case NetCmd::WifiGotIp:
        wlanHandleStaGotIpNetCmd();
        break;
    case NetCmd::WifiReconnect:
        wlanHandleStaReconnectNetCmd();
        break;
    case NetCmd::ChayaPublish:
        mqttRunChayaPublishOnNetworkTask();
        break;
    case NetCmd::FactoryResetRequested:
        resetAllSettings();
        break;
    }
}

static void networkTaskFn(void *) {
    chayaTaskWatchdogSubscribe(TAG);
    ESP_LOGI(TAG, "network task core=%d poll=%u/%u ms", static_cast<int>(xPortGetCoreID()),
             static_cast<unsigned>(kNetworkPollApMs), static_cast<unsigned>(kNetworkPollStaMs));
    static uint32_t s_stackLogCounter = 0;
    for (;;) {
        NetCmd cmd;
        const uint32_t pollMs = configIsApMode() ? kNetworkPollApMs : kNetworkPollStaMs;
        bool hasCmd = false;
        if (s_mqttSettingsChangedDeferred &&
            !mqttSettingsApplyShouldDefer(wlanEpdRefreshActive(), g_factoryResetQueued.load(std::memory_order_acquire),
                                          g_systemShutdownInProgress.load(std::memory_order_acquire))) {
            s_mqttSettingsChangedDeferred = false;
            cmd = NetCmd::MqttSettingsChanged;
            hasCmd = true;
        } else {
            hasCmd = xQueueReceive(g_netCmdQueue, &cmd, pdMS_TO_TICKS(pollMs)) == pdTRUE;
        }

        if (hasCmd) {
            handleNetCommand(cmd);
        }

        wlanLoop();

        if (!configIsApMode()) {
            mqttLoop();
        }
        if (mqttChayaPublishAsyncIsPending()) {
            mqttRunChayaPublishOnNetworkTask();
        }
        chayaTaskWatchdogReset();
        logTaskStackHighWaterPeriodic(TAG, s_stackLogCounter, 120);
    }
}

void networkTaskStart() {
    const BaseType_t ok = xTaskCreatePinnedToCore(networkTaskFn, "network", kNetworkTaskStackBytes, nullptr, 5, nullptr, 1);
    if (ok != pdPASS) {
        ESP_LOGE(TAG, "network task create failed");
        abort();
    }
}
