#include "ota_task.hpp"

#include "ota/ota.hpp"

#include "async/task_config.hpp"
#include "diag/stack_monitor.hpp"
#include "diag/task_watchdog.hpp"

#include <Arduino.h>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "util/log_tag.hpp"

DEFINE_LOG_TAG("OTATASK");

// Isolated stack for GitHub probe + blocking OTA write.

static std::atomic<TaskHandle_t> s_otaTaskHandle{nullptr};

constexpr uint32_t kOtaIdleWaitMs = 60000U;
constexpr uint32_t kOtaIdlePollMs = 1000U;

static void waitForOtaWakeOrTimeout() {
    uint32_t remainingMs = kOtaIdleWaitMs;
    while (remainingMs > 0) {
        const uint32_t sliceMs = (remainingMs > kOtaIdlePollMs) ? kOtaIdlePollMs : remainingMs;
        if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(sliceMs)) > 0) {
            return;
        }
        chayaTaskWatchdogReset();
        remainingMs -= sliceMs;
    }
}

static void otaTaskFn(void *) {
    // HTTP is already live. Publish before the first queue drain so no wake is lost.
    s_otaTaskHandle.store(xTaskGetCurrentTaskHandle(), std::memory_order_release);
    static uint32_t s_stackLogCounter = 0;
    for (;;) {
        chayaTaskWatchdogUnsubscribe(TAG);
        otaLoop();
        chayaTaskWatchdogSubscribe(TAG);
        chayaTaskWatchdogReset();
        logTaskStackHighWaterPeriodic(TAG, s_stackLogCounter, 600);
        waitForOtaWakeOrTimeout();
    }
}

void otaTaskWake() {
    if (const TaskHandle_t handle = s_otaTaskHandle.load(std::memory_order_acquire)) {
        (void)xTaskNotifyGive(handle);
    }
}

void otaTaskStart() {
    const BaseType_t ok = xTaskCreatePinnedToCore(otaTaskFn, "ota", kOtaTaskStackBytes, nullptr, 4, nullptr, 1);
    if (ok != pdPASS) {
        ESP_LOGE(TAG, "OTA task create failed");
        abort();
    }
}
