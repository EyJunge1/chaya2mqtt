#include "display.hpp"
#include "display_task_internal.hpp"
#include "internal.hpp"

#include "async/system_lifecycle.hpp"
#include "util/log_tag.hpp"

#include <Arduino.h>
#include <atomic>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>

DEFINE_LOG_TAG("DISP");

namespace {
std::atomic<bool> s_contentAllowed{false};
} // namespace

void displaySetContentAllowed(bool allowed) {
    const bool wasAllowed = s_contentAllowed.exchange(allowed, std::memory_order_acq_rel);
    if (!wasAllowed && allowed) {
        displayTaskSetDesiredHeartIcon(DisplayHeartIcon::Filled);
    }
}

bool displayContentAllowed() { return s_contentAllowed.load(std::memory_order_acquire); }

void displaySetDesiredHeartIcon(DisplayHeartIcon icon) { displayTaskSetDesiredHeartIcon(icon); }

bool displayRequest(DisplayMsg::Cmd cmd, DisplayRequestMode mode, uint32_t waitMs) {
    if (g_systemShutdownInProgress.load(std::memory_order_acquire) && mode != DisplayRequestMode::PowerOffWait) {
        return false;
    }
    switch (mode) {
    case DisplayRequestMode::Content: {
        if (cmd != DisplayMsg::Cmd::DrawHeart) {
            ESP_LOGW(TAG, "displayRequest Content only supports DrawHeart");
            return false;
        }
        if (!displayContentAllowed()) {
            return true;
        }
        return displayPostHeartRedraw(pdMS_TO_TICKS(waitMs));
    }
    case DisplayRequestMode::BootIfChanged: {
        if (cmd == DisplayMsg::Cmd::DrawHeart) {
            if (!displayContentAllowed()) {
                return true;
            }
            displayTaskDrainDrawIdleSem();
            return displayPostHeartBootIfChanged(pdMS_TO_TICKS(waitMs));
        }
        if (cmd == DisplayMsg::Cmd::DrawSplash) {
            displayTaskDrainDrawIdleSem();
            ESP_LOGI(TAG, "splash queued");
            if (displayPostMsg(DisplayMsg::Cmd::DrawSplash, kDrawOnlyIfViewChanged, pdMS_TO_TICKS(waitMs))) {
                displayTaskSetSplashDrawPending(false);
                return true;
            }
            displayTaskSetSplashDrawPending(true);
            return false;
        }
        ESP_LOGW(TAG, "displayRequest BootIfChanged unsupported cmd=%d", static_cast<int>(cmd));
        return false;
    }
    case DisplayRequestMode::PowerOffWait: {
        if (cmd != DisplayMsg::Cmd::DrawPowerOff) {
            ESP_LOGW(TAG, "displayRequest PowerOffWait only supports DrawPowerOff");
            return false;
        }
        return displayTaskDrawPowerOffAndWait(waitMs);
    }
    }
    return false;
}

bool displayWaitDrawIdle(uint32_t timeoutMs) { return displayTaskWaitDrawIdle(timeoutMs); }

void displayClearPowerOffPending() { displayTaskClearPowerOffPending(); }

void displayInit() {
    displayHwInitPins();
    /*
     * Do not register loopTask with esp_task_wdt: full-window 4C e-paper refresh can block ~20s
     * inside nextPage(), which would trigger a task WDT abort. Long draws are expected on this device.
     */
    // A boot with an unchanged view may never draw. Leave panel power-on to displayResumeSpiForDraw().
}

void displayStartTask() { displayTaskStart(); }
