#include "app_task.hpp"

#include "async/task_handles.hpp"
#include "battery/battery.hpp"
#include "battery/battery_config.hpp"
#include "config/app_config.hpp"
#include "display/display.hpp"
#include "display/display_config.hpp"
#include "display/display_link_pure.hpp"
#include "heart/counter.hpp"
#include "led/led.hpp"
#include "mqtt/mqtt.hpp"
#include "ota/ota.hpp"
#include "ota/ota_health.hpp"
#include "web/admin.hpp"
#include "wifi/wlan.hpp"

#include "async/task_config.hpp"
#include "diag/stack_monitor.hpp"
#include "diag/task_watchdog.hpp"

#include <Arduino.h>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <esp_heap_caps.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "util/log_tag.hpp"

DEFINE_LOG_TAG("APP");

// Housekeeping: deferred web work, counter baselines/NVS, not time-critical.

static std::atomic<TaskHandle_t> s_appTaskHandle{nullptr};

void appTaskNotify() {
    if (const TaskHandle_t handle = s_appTaskHandle.load(std::memory_order_acquire)) {
        xTaskNotifyGive(handle);
    }
}

static void appTaskPollDisplayLinkStatus() {
    if (configIsApMode() || !wlanIsSetupComplete()) {
        return;
    }

    static DisplayLinkState s_link{};
    static DisplayHeartIcon s_lastIcon = DisplayHeartIcon::Filled;
    static bool s_wasContentAllowed = false;

    const bool contentAllowed = displayContentAllowed();
    if (!contentAllowed) {
        s_wasContentAllowed = false;
        return;
    }
    if (!s_wasContentAllowed) {
        s_wasContentAllowed = true;
        s_link = {};
        s_lastIcon = DisplayHeartIcon::Filled;
        displaySetDesiredHeartIcon(DisplayHeartIcon::Filled);
    }

    const bool wifiConnected = wlanStaConnectedOk();
    const bool mqttConnected = mqttIsConnected();
    const DisplayHeartIcon icon =
        displayHeartIconDecide(false, wifiConnected, mqttConnected, millis(), kDisplayOfflineGraceMs, s_link);
    if (icon == s_lastIcon) {
        return;
    }
    s_lastIcon = icon;
    displaySetDesiredHeartIcon(icon);
    (void)displayRequest(DisplayMsg::Cmd::DrawHeart, DisplayRequestMode::Content);
    if (icon == DisplayHeartIcon::Crack) {
        ledPlayPreset(LedPreset::LinkDown);
    }
    ESP_LOGI(TAG, "display heart icon -> %s", icon == DisplayHeartIcon::Crack ? "crack" : "filled");
}

static void appTaskFn(void *) {
    s_appTaskHandle.store(xTaskGetCurrentTaskHandle(), std::memory_order_release);
    chayaTaskWatchdogSubscribe(TAG);
    static uint32_t s_stackLogCounter = 0;
#if defined(CORE_DEBUG_LEVEL) && CORE_DEBUG_LEVEL > 0
    static uint32_t s_heapLogCounter = 0;
#endif
    uint32_t lastBatteryMs = millis() - kBatteryPollMs;
    for (;;) {
        (void)ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(500));

        if (otaHealthWindowElapsed(wlanIsSetupComplete(), wlanIsBootWifiSettled(), wlanStaConnectedOk(), wlanBootSettledAtMs(),
                                   millis())) {
            otaTryMarkValidAfterHealthCheck();
        }

        webAdminLoop();

        if (!configIsApMode()) {
            heartCheckDay();
            maybePeriodicallyResetCounters();
            maybeResetDisplayBaselinesWhenCapped();
        }
        maybeSaveAllHeartCounters();

        appTaskPollDisplayLinkStatus();

        const uint32_t nowMs = millis();
        if (deadlineReached(lastBatteryMs, kBatteryPollMs, nowMs)) {
            lastBatteryMs = nowMs;
            batteryPoll();
            // SoftAP keeps the WIFI QR / title splash — never overlay the heart there.
            if (!configIsApMode()) {
                // Heart redraw decide skips when battery icon level is unchanged.
                (void)displayRequest(DisplayMsg::Cmd::DrawHeart, DisplayRequestMode::Content);
            }
        }

#if defined(CORE_DEBUG_LEVEL) && CORE_DEBUG_LEVEL > 0
        ++s_heapLogCounter;
        if (s_heapLogCounter >= 120U) {
            s_heapLogCounter = 0U;
            ESP_LOGI(TAG, "heap free=%zu min=%zu largest=%zu", static_cast<size_t>(esp_get_free_heap_size()),
                     static_cast<size_t>(esp_get_minimum_free_heap_size()),
                     static_cast<size_t>(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)));
            const auto logRegion = [](const char *name, uint32_t caps) {
                multi_heap_info_t info{};
                heap_caps_get_info(&info, caps | MALLOC_CAP_8BIT);
                ESP_LOGI(TAG, "%s free=%zu min=%zu largest=%zu", name, info.total_free_bytes, info.minimum_free_bytes,
                         info.largest_free_block);
            };
            logRegion("internal", MALLOC_CAP_INTERNAL);
            logRegion("psram", MALLOC_CAP_SPIRAM);
        }
#endif

        chayaTaskWatchdogReset();
        logTaskStackHighWaterPeriodic(TAG, s_stackLogCounter, 120);
    }
}

void appTaskStart() {
    const BaseType_t ok = xTaskCreatePinnedToCore(appTaskFn, "app", kAppTaskStackBytes, nullptr, 4, nullptr, 1);
    if (ok != pdPASS) {
        ESP_LOGE(TAG, "app task create failed");
        abort();
    }
}
