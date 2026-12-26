#include "display.hpp"
#include "display_task_internal.hpp"
#include "internal.hpp"

#include "async/event_types.hpp"
#include "async/system_lifecycle.hpp"
#include "async/task_config.hpp"
#include "async/task_handles.hpp"
#include "battery/battery.hpp"
#include "config/app_config.hpp"
#include "diag/stack_monitor.hpp"
#include "display_link_pure.hpp"
#include "display_refresh_pure.hpp"
#include "draw_pure.hpp"
#include "heart/counter.hpp"
#include "heart/counter_pure.hpp"
#include "led/led.hpp"
#include "util/log_tag.hpp"
#include "wifi/wlan.hpp"

#include <Arduino.h>
#include <atomic>
#include <climits>
#include <cstdint>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <utility>

DEFINE_LOG_TAG("DISP");

// Only this task uses SPI/EPD; everyone else posts DisplayMsg.

static std::atomic<bool> s_heartDrawQueued{false};
static std::atomic<bool> s_heartDrawPending{false};
static std::atomic<bool> s_splashDrawPending{false};
static std::atomic<int> s_lastDrawnRx{INT32_MIN};
static std::atomic<int> s_lastDrawnTx{INT32_MIN};
static std::atomic<int> s_lastDrawnShownRx{INT32_MIN};
static std::atomic<int> s_lastDrawnShownTx{INT32_MIN};
static std::atomic<unsigned long> s_lastHeartRedrawEnqueueMs{0};
static std::atomic<uint8_t> s_desiredHeartIcon{std::to_underlying(DisplayHeartIcon::Filled)};
static std::atomic<uint8_t> s_lastDrawnHeartIcon{std::to_underlying(DisplayHeartIcon::Filled)};
/** Sentinel until the first heart paint records a real battery glyph. */
static constexpr uint8_t kBatteryIconUnset = 0xFFU;
static std::atomic<uint8_t> s_lastDrawnBatteryIcon{kBatteryIconUnset};
/** Sentinel until the first heart paint records E-Ink dark mode. */
static constexpr uint8_t kEinkDarkUnset = 0xFFU;
static std::atomic<uint8_t> s_lastDrawnEinkDark{kEinkDarkUnset};
/** True only while a soft-off that will enter deep sleep has queued DrawPowerOff. */
static std::atomic<bool> s_powerOffPending{false};
static std::atomic<bool> s_powerOffDrawSucceeded{false};
static SemaphoreHandle_t s_drawIdleSem = nullptr;
static SemaphoreHandle_t s_powerOffDoneSem = nullptr;
static SemaphoreHandle_t s_displayPostMutex = nullptr;

void displayTaskClearPowerOffPending() { s_powerOffPending.store(false, std::memory_order_release); }

void displayTaskSetDesiredHeartIcon(DisplayHeartIcon icon) {
    s_desiredHeartIcon.store(std::to_underlying(icon), std::memory_order_release);
}

DisplayHeartIcon displayTaskDesiredHeartIcon() {
    return static_cast<DisplayHeartIcon>(s_desiredHeartIcon.load(std::memory_order_acquire));
}

bool displayPostMsg(DisplayMsg::Cmd cmd, uint32_t payload, TickType_t waitTicks) {
    if (s_displayPostMutex == nullptr || xSemaphoreTake(s_displayPostMutex, waitTicks) != pdTRUE) {
        ESP_LOGW(TAG, "display post mutex unavailable (cmd=%d)", static_cast<int>(cmd));
        return false;
    }
    if (cmd != DisplayMsg::Cmd::DrawPowerOff && s_powerOffPending.load(std::memory_order_acquire)) {
        xSemaphoreGive(s_displayPostMutex);
        return false;
    }
    DisplayMsg msg{cmd, payload};
    const bool queued = xQueueSend(g_displayCmdQueue, &msg, waitTicks) == pdTRUE;
    xSemaphoreGive(s_displayPostMutex);
    if (!queued) {
        ESP_LOGW(TAG, "display queue full (cmd=%d)", static_cast<int>(cmd));
        return false;
    }
    return true;
}

bool displayPostHeartRedraw(TickType_t waitTicks) {
    if (g_systemShutdownInProgress.load(std::memory_order_acquire) || s_powerOffPending.load(std::memory_order_acquire)) {
        return false;
    }
    // Waiting title / SoftAP: never queue heart content over ProductTitle or SetupQr.
    if (!displayContentAllowed()) {
        s_heartDrawPending.store(false, std::memory_order_release);
        return true;
    }
    const int rx = heartCounter.load(std::memory_order_relaxed);
    const int tx = heartSentCounter.load(std::memory_order_relaxed);
    const int shownRx = heartDisplayRxDelta();
    const int shownTx = heartDisplayTxDelta();
    const unsigned long nowMs = millis();
    const unsigned long lastMs = s_lastHeartRedrawEnqueueMs.load(std::memory_order_relaxed);
    const bool iconChanged =
        s_desiredHeartIcon.load(std::memory_order_acquire) != s_lastDrawnHeartIcon.load(std::memory_order_acquire);
    const uint8_t batteryIcon = std::to_underlying(displayBatteryIcon(batteryPercent()));
    const bool batteryIconChanged = batteryIcon != s_lastDrawnBatteryIcon.load(std::memory_order_acquire);
    const uint8_t einkDark = configGetEinkDark() ? 1U : 0U;
    const bool einkDarkChanged = einkDark != s_lastDrawnEinkDark.load(std::memory_order_acquire);
    const DisplayHeartRedrawDecision decision = displayHeartRedrawDecide(
        rx, tx, s_lastDrawnRx.load(std::memory_order_relaxed), s_lastDrawnTx.load(std::memory_order_relaxed), iconChanged,
        batteryIconChanged, nowMs, lastMs, kHeartRedrawMinIntervalMs, shownRx, shownTx,
        s_lastDrawnShownRx.load(std::memory_order_relaxed), s_lastDrawnShownTx.load(std::memory_order_relaxed), einkDarkChanged);
    if (displayHeartSkipClearsPending(decision)) {
        const int rxAgain = heartCounter.load(std::memory_order_relaxed);
        const int txAgain = heartSentCounter.load(std::memory_order_relaxed);
        const int shownRxAgain = heartDisplayRxDelta();
        const int shownTxAgain = heartDisplayTxDelta();
        const bool iconChangedAgain =
            s_desiredHeartIcon.load(std::memory_order_acquire) != s_lastDrawnHeartIcon.load(std::memory_order_acquire);
        const uint8_t batteryIconAgain = std::to_underlying(displayBatteryIcon(batteryPercent()));
        const bool batteryIconChangedAgain = batteryIconAgain != s_lastDrawnBatteryIcon.load(std::memory_order_acquire);
        const uint8_t einkDarkAgain = configGetEinkDark() ? 1U : 0U;
        const bool einkDarkChangedAgain = einkDarkAgain != s_lastDrawnEinkDark.load(std::memory_order_acquire);
        const DisplayHeartRedrawDecision again = displayHeartRedrawDecide(
            rxAgain, txAgain, s_lastDrawnRx.load(std::memory_order_relaxed), s_lastDrawnTx.load(std::memory_order_relaxed),
            iconChangedAgain, batteryIconChangedAgain, millis(), s_lastHeartRedrawEnqueueMs.load(std::memory_order_relaxed),
            kHeartRedrawMinIntervalMs, shownRxAgain, shownTxAgain, s_lastDrawnShownRx.load(std::memory_order_relaxed),
            s_lastDrawnShownTx.load(std::memory_order_relaxed), einkDarkChangedAgain);
        if (displayHeartSkipClearsPendingAfterReread(decision, again)) {
            s_heartDrawPending.store(false, std::memory_order_release);
            return true;
        }
        if (again == DisplayHeartRedrawDecision::DeferPending) {
            s_heartDrawPending.store(true, std::memory_order_release);
            return false;
        }
        if (again == DisplayHeartRedrawDecision::QueueNow) {
            // Paint re-reads counters; enqueue so the deferred change is not dropped.
        }
    }
    if (decision == DisplayHeartRedrawDecision::DeferPending) {
        s_heartDrawPending.store(true, std::memory_order_release);
        return false;
    }
    if (s_heartDrawQueued.exchange(true, std::memory_order_acq_rel)) {
        // A draw is already queued/running; remember that counters may still move.
        s_heartDrawPending.store(true, std::memory_order_release);
        return true;
    }
    // Clear before publishing: the consumer may already have scheduled a retry when xQueueSend returns.
    s_heartDrawPending.store(false, std::memory_order_release);
    if (!displayPostMsg(DisplayMsg::Cmd::DrawHeart, 0, waitTicks)) {
        s_heartDrawQueued.store(false, std::memory_order_release);
        s_heartDrawPending.store(true, std::memory_order_release);
        return false;
    }
    return true;
}

bool displayPostHeartBootIfChanged(TickType_t waitTicks) {
    if (s_powerOffPending.load(std::memory_order_acquire)) {
        return false;
    }
    // Share the Content coalesce flag so a concurrent Content post only sets pending
    // instead of queuing a second full-window heart refresh.
    if (s_heartDrawQueued.exchange(true, std::memory_order_acq_rel)) {
        return true;
    }
    if (!displayPostMsg(DisplayMsg::Cmd::DrawHeart, kDrawOnlyIfViewChanged, waitTicks)) {
        s_heartDrawQueued.store(false, std::memory_order_release);
        s_heartDrawPending.store(true, std::memory_order_release);
        return false;
    }
    return true;
}

static TickType_t displayHeartPendingWaitTicks(const DisplayHeartRetry &retry) {
    constexpr unsigned long kIdlePollMs = 1000UL;
    // Deferred work cannot be posted during shutdown. Do not spin on an expired timer.
    if (g_systemShutdownInProgress.load(std::memory_order_acquire) || s_powerOffPending.load(std::memory_order_acquire)) {
        return pdMS_TO_TICKS(kIdlePollMs);
    }
    const unsigned long now = millis();
    const unsigned long waitMs =
        displayHeartRedrawWaitMs(now, s_lastHeartRedrawEnqueueMs.load(std::memory_order_relaxed), kHeartRedrawMinIntervalMs,
                                 s_heartDrawPending.load(std::memory_order_acquire), retry.remaining(now));
    if (waitMs == ULONG_MAX) {
        // Finite idle poll so a deferred pending flag set by another task is noticed.
        return pdMS_TO_TICKS(kIdlePollMs);
    }
    if (waitMs == 0UL) {
        return 0;
    }
    const TickType_t ticks = pdMS_TO_TICKS(waitMs);
    return ticks == 0 ? 1 : ticks;
}

static void displaySignalDrawIdle() {
    if (s_drawIdleSem != nullptr) {
        (void)xSemaphoreGive(s_drawIdleSem);
    }
}

static bool displayBeginPersistentRefresh(bool persistRequired) {
    // Two-phase panel state: persist Unknown before the first waveform. Any
    // reset or power loss from here until configSetDisplayView() forces the
    // next boot to repaint instead of trusting a partially refreshed panel.
    if (!configInvalidateDisplayView()) {
        if (persistRequired) {
            ESP_LOGE(TAG, "EPD refresh cancelled: failed to persist unknown view");
            return false;
        }
        ESP_LOGW(TAG, "EPD refresh: persist unknown view failed — continuing");
    }
    constexpr uint8_t kPrepareAttempts = 3;
    for (uint8_t attempt = 0; attempt < kPrepareAttempts; ++attempt) {
        if (wlanBeginLowInterferenceForEpd()) {
            return true;
        }
        vTaskDelay(pdMS_TO_TICKS(250U * (attempt + 1U)));
    }
    ESP_LOGE(TAG, "EPD refresh deferred: WLAN low-interference setup failed");
    return false;
}

/**
 * Shared EPD refresh pipeline: low-interference prep, LED pulse, draw, WiFi restore,
 * persist view. DrawFn returns the view to store in NVS (may differ from logView).
 */
template <typename DrawFn>
static bool runEpdRefresh(DisplayView logView, const char *label, DrawFn &&draw, bool persistRequired = true,
                          bool requireContentAllowed = false) {
    if (!displayBeginPersistentRefresh(persistRequired)) {
        return false;
    }
    const auto stillRequested = [logView, requireContentAllowed]() {
        if (logView == DisplayView::ProductTitle || logView == DisplayView::SetupQr) {
            return displaySplashCurrent();
        }
        return !requireContentAllowed || displayContentAllowed();
    };
    if (!stillRequested()) {
        wlanEndLowInterferenceForEpd();
        return false;
    }
    if (displayViewIsHeartFamily(logView)) {
        s_lastHeartRedrawEnqueueMs.store(millis(), std::memory_order_relaxed);
    }
    ESP_LOGI(TAG, "EPD refresh start view=%d (%s)", static_cast<int>(logView), label);
    const unsigned long refreshStartMs = millis();
    ledRefreshPulseHold();
    if (!stillRequested()) {
        ledRefreshPulseEnd();
        wlanEndLowInterferenceForEpd();
        return false;
    }
    const DisplayView drawnView = draw();
    if (requireContentAllowed && !displayContentAllowed()) {
        ledRefreshPulseEnd();
        wlanEndLowInterferenceForEpd();
        return false;
    }
    ledRefreshPulseEnd();
    wlanEndLowInterferenceForEpd();
    if (displayPanel().panel().hw().busyTimedOut()) {
        ESP_LOGE(TAG, "EPD BUSY timeout; leaving view unknown");
        return false;
    }
    (void)configSetDisplayView(drawnView);
    const unsigned long refreshMs = millis() - refreshStartMs;
    ESP_LOGI(TAG, "EPD refresh done view=%d ms=%lu (%s)", static_cast<int>(drawnView), refreshMs, label);
    (void)refreshMs;
    return true;
}

static void displayTaskFn(void *) {
    /* No esp_task_wdt on this task: E-Ink full refresh can block >> default TWDT interval (see displayInit). */
    static uint32_t s_stackLogCounter = 0;
    DisplayHeartRetry retry{};
    for (;;) {
        DisplayMsg msg;
        const TickType_t waitTicks = displayHeartPendingWaitTicks(retry);
        if (xQueueReceive(g_displayCmdQueue, &msg, waitTicks) != pdTRUE) {
            // Trailing-edge timeout: flush a deferred heart redraw with the latest counters.
            if (s_splashDrawPending.exchange(false, std::memory_order_acq_rel) && displaySplashCurrent() &&
                !s_powerOffPending.load(std::memory_order_acquire) &&
                !displayPostMsg(DisplayMsg::Cmd::DrawSplash, kDrawOnlyIfViewChanged, 0)) {
                s_splashDrawPending.store(true, std::memory_order_release);
            }
            if (s_heartDrawPending.load(std::memory_order_acquire) && !s_powerOffPending.load(std::memory_order_acquire)) {
                (void)displayPostHeartRedraw(0);
            }
            logTaskStackHighWaterPeriodic("DISP", s_stackLogCounter, 600);
            continue;
        }
        switch (msg.cmd) {
        case DisplayMsg::Cmd::DrawHeart: {
            // Discard pending heart paints after broker removal or a switch to SoftAP.
            if (!displayContentAllowed()) {
                ESP_LOGI(TAG, "heart draw skipped; not content-allowed");
                s_heartDrawQueued.store(false, std::memory_order_release);
                s_heartDrawPending.store(false, std::memory_order_release);
                break;
            }
            // Also gate fresh producer messages; a queue notification bypasses the receive timeout.
            if (retry.remaining(millis()) != 0UL) {
                s_heartDrawQueued.store(false, std::memory_order_release);
                s_heartDrawPending.store(true, std::memory_order_release);
                break;
            }
            const DisplayHeartIcon icon = displayTaskDesiredHeartIcon();
            const DisplayView targetView = displayViewForHeartIcon(icon);
            if (!displayRefreshRequired(configGetDisplayView(), targetView, msg.payload == kDrawOnlyIfViewChanged)) {
                ESP_LOGI(TAG, "heart view unchanged; refresh skipped");
                s_heartDrawQueued.store(false, std::memory_order_release);
                if (s_heartDrawPending.exchange(false, std::memory_order_acq_rel)) {
                    (void)displayPostHeartRedraw(0);
                }
                break;
            }
            HeartCounterDrawSnapshot drawn{};
            const bool dark = configGetEinkDark();
            if (!runEpdRefresh(
                    targetView, "heart",
                    [&]() {
                        drawn = drawHeartWithNumber(icon, dark);
                        return targetView;
                    },
                    true, true)) {
                if (displayContentAllowed()) {
                    retry.failed(millis());
                }
                s_heartDrawQueued.store(false, std::memory_order_release);
                s_heartDrawPending.store(true, std::memory_order_release);
                break;
            }
            retry = {};
            const int paintedShownRx = heartCounterDeltaPure(drawn.heartCounterRaw, drawn.counterBaselineRaw);
            const int paintedShownTx = heartCounterDeltaPure(drawn.heartSentCounterRaw, drawn.sentCountBaselineRaw);
            s_lastDrawnRx.store(drawn.heartCounterRaw, std::memory_order_relaxed);
            s_lastDrawnTx.store(drawn.heartSentCounterRaw, std::memory_order_relaxed);
            s_lastDrawnShownRx.store(paintedShownRx, std::memory_order_relaxed);
            s_lastDrawnShownTx.store(paintedShownTx, std::memory_order_relaxed);
            s_lastDrawnHeartIcon.store(std::to_underlying(icon), std::memory_order_release);
            const uint8_t paintedBatteryIcon = drawn.batteryIcon;
            s_lastDrawnBatteryIcon.store(paintedBatteryIcon, std::memory_order_release);
            const uint8_t paintedEinkDark = dark ? 1U : 0U;
            s_lastDrawnEinkDark.store(paintedEinkDark, std::memory_order_release);
            s_heartDrawQueued.store(false, std::memory_order_release);
            const bool hadPending = s_heartDrawPending.exchange(false, std::memory_order_acq_rel);
            const bool iconChanged = displayTaskDesiredHeartIcon() != icon;
            const bool batteryIconChanged = std::to_underlying(displayBatteryIcon(batteryPercent())) != paintedBatteryIcon;
            const bool einkDarkChanged = (configGetEinkDark() ? 1U : 0U) != paintedEinkDark;
            if (displayHeartNeedsFollowUpRedraw(
                    drawn.heartCounterRaw, drawn.heartSentCounterRaw, heartCounter.load(std::memory_order_relaxed),
                    heartSentCounter.load(std::memory_order_relaxed), iconChanged, batteryIconChanged, hadPending, paintedShownRx,
                    paintedShownTx, heartDisplayRxDelta(), heartDisplayTxDelta(), einkDarkChanged)) {
                (void)displayPostHeartRedraw(0);
            }
            break;
        }
        case DisplayMsg::Cmd::DrawSplash: {
            if (!displaySplashCurrent()) {
                break;
            }
            retry = {};
            const DisplayView targetView = displaySplashTargetView();
            if (!displayRefreshRequired(configGetDisplayView(), targetView, msg.payload == kDrawOnlyIfViewChanged)) {
                ESP_LOGI(TAG, "splash view unchanged; refresh skipped");
                s_splashDrawPending.store(false, std::memory_order_release);
                if (s_heartDrawPending.exchange(false, std::memory_order_acq_rel)) {
                    (void)displayPostHeartRedraw(0);
                }
                break;
            }
            if (!runEpdRefresh(targetView, "splash", []() { return drawSplashScreen(); })) {
                if (displaySplashCurrent()) {
                    s_splashDrawPending.store(true, std::memory_order_release);
                }
                break;
            }
            s_splashDrawPending.store(false, std::memory_order_release);
            if (s_heartDrawPending.exchange(false, std::memory_order_acq_rel)) {
                (void)displayPostHeartRedraw(0);
            }
            break;
        }
        case DisplayMsg::Cmd::DrawPowerOff:
            if (!displayViewNeedsRefresh(configGetDisplayView(), DisplayView::PowerOff)) {
                ESP_LOGI(TAG, "power-off view unchanged; refresh skipped");
                s_powerOffDrawSucceeded.store(true, std::memory_order_release);
                s_heartDrawPending.store(false, std::memory_order_release);
                if (s_powerOffDoneSem != nullptr) {
                    (void)xSemaphoreGive(s_powerOffDoneSem);
                }
                break;
            }
            if (!runEpdRefresh(
                    DisplayView::PowerOff, "power-off",
                    []() {
                        drawPowerOffScreen();
                        return DisplayView::PowerOff;
                    },
                    false)) {
                s_powerOffDrawSucceeded.store(false, std::memory_order_release);
                s_heartDrawPending.store(false, std::memory_order_release);
                if (s_powerOffDoneSem != nullptr) {
                    (void)xSemaphoreGive(s_powerOffDoneSem);
                }
                break;
            }
            s_powerOffDrawSucceeded.store(true, std::memory_order_release);
            s_heartDrawPending.store(false, std::memory_order_release);
            if (s_powerOffDoneSem != nullptr) {
                (void)xSemaphoreGive(s_powerOffDoneSem);
            }
            break;
        }
        displaySignalDrawIdle();
        logTaskStackHighWaterPeriodic("DISP", s_stackLogCounter, 600);
    }
}

void displayTaskDrainDrawIdleSem() {
    if (s_drawIdleSem != nullptr) {
        while (xSemaphoreTake(s_drawIdleSem, 0) == pdTRUE) {
        }
    }
}

void displayTaskSetSplashDrawPending(bool pending) { s_splashDrawPending.store(pending, std::memory_order_release); }

bool displayTaskWaitDrawIdle(uint32_t timeoutMs) {
    if (s_drawIdleSem == nullptr) {
        return false;
    }
    return xSemaphoreTake(s_drawIdleSem, pdMS_TO_TICKS(timeoutMs)) == pdTRUE;
}

bool displayTaskDrawPowerOffAndWait(uint32_t timeoutMs) {
    if (s_powerOffDoneSem == nullptr || s_displayPostMutex == nullptr) {
        return false;
    }
    while (xSemaphoreTake(s_powerOffDoneSem, 0) == pdTRUE) {
    }
    s_powerOffDrawSucceeded.store(false, std::memory_order_release);
    if (xSemaphoreTake(s_displayPostMutex, pdMS_TO_TICKS(1000)) != pdTRUE) {
        ESP_LOGW(TAG, "power-off display post mutex unavailable");
        return false;
    }
    s_powerOffPending.store(true, std::memory_order_release);
    const DisplayMsg msg{DisplayMsg::Cmd::DrawPowerOff, 0};
    const bool queued = xQueueSend(g_displayCmdQueue, &msg, pdMS_TO_TICKS(1000)) == pdTRUE;
    if (!queued) {
        s_powerOffPending.store(false, std::memory_order_release);
    }
    xSemaphoreGive(s_displayPostMutex);
    if (!queued) {
        ESP_LOGW(TAG, "power-off display queue full");
        return false;
    }
    ESP_LOGI(TAG, "power-off screen queued");
    const bool completed = xSemaphoreTake(s_powerOffDoneSem, pdMS_TO_TICKS(timeoutMs)) == pdTRUE;
    return completed && s_powerOffDrawSucceeded.load(std::memory_order_acquire);
}

void displayTaskStart() {
    if (s_drawIdleSem == nullptr) {
        s_drawIdleSem = xSemaphoreCreateBinary();
        if (s_drawIdleSem == nullptr) {
            ESP_LOGE(TAG, "draw idle semaphore create failed");
            abort();
        }
    }
    if (s_powerOffDoneSem == nullptr) {
        s_powerOffDoneSem = xSemaphoreCreateBinary();
        if (s_powerOffDoneSem == nullptr) {
            ESP_LOGE(TAG, "power-off semaphore create failed");
            abort();
        }
    }
    if (s_displayPostMutex == nullptr) {
        s_displayPostMutex = xSemaphoreCreateMutex();
        if (s_displayPostMutex == nullptr) {
            ESP_LOGE(TAG, "display post mutex create failed");
            abort();
        }
    }
    const BaseType_t ok = xTaskCreatePinnedToCore(displayTaskFn, "display", kDisplayTaskStackBytes, nullptr, 3, nullptr, 1);
    if (ok != pdPASS) {
        ESP_LOGE(TAG, "display task create failed");
        abort();
    }
}
