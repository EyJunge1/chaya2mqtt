#include "battery.hpp"

#include "async/sse_dirty.hpp"
#include "battery_config.hpp"
#include "battery_pure.hpp"
#include "button/button_config.hpp"
#include "button/button_soft_off_pure.hpp"
#include "hw/pins.hpp"

#include <Arduino.h>

#include <driver/rtc_io.h>
#include <esp_log.h>
#include <esp_sleep.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <mutex>
#include <span>

#include "util/log_tag.hpp"

DEFINE_LOG_TAG("BAT");

namespace {

// Both the app and OTA tasks can initiate an ADC conversion.
std::mutex s_pollMutex;
std::mutex s_cacheMutex;
BatteryCache s_cache;
int s_lastPublishedMv = -1;

int readPackMilliVolts() {
    const auto pin = static_cast<uint8_t>(pins::kBatAdc);
    int samples[kBatteryAdcSamples];
    for (int i = 0; i < kBatteryAdcSamples; ++i) {
        samples[i] = static_cast<int>(analogReadMilliVolts(pin));
    }
    return batteryPackMilliVoltsFromAdcSamples(std::span<const int>{samples}, kBatteryDividerRatio);
}

int pwrLevelForExt1(gpio_num_t pwrGpio, bool rtcPad) {
    return rtcPad ? rtc_gpio_get_level(pwrGpio) : digitalRead(pins::kPwrButton);
}

bool configurePwrRtcPad(gpio_num_t pwrGpio) {
    const esp_err_t initErr = rtc_gpio_init(pwrGpio);
    if (initErr != ESP_OK) {
        ESP_LOGW(TAG, "rtc_gpio_init PWR: %s — using digitalRead", esp_err_to_name(initErr));
        return false;
    }
    const esp_err_t inputErr = rtc_gpio_set_direction(pwrGpio, RTC_GPIO_MODE_INPUT_ONLY);
    if (inputErr != ESP_OK) {
        ESP_LOGW(TAG, "RTC PWR input: %s — using digitalRead", esp_err_to_name(inputErr));
        (void)rtc_gpio_deinit(pwrGpio);
        pinMode(pins::kPwrButton, INPUT_PULLUP);
        return false;
    }
    (void)rtc_gpio_pulldown_dis(pwrGpio);
    (void)rtc_gpio_pullup_en(pwrGpio);
    return true;
}

void waitPwrSettledHigh(gpio_num_t pwrGpio, bool rtcPad) {
    SoftOffReleaseSettle settle{};
    for (;;) {
        const unsigned long nowMs = millis();
        if (softOffReleaseSettled(settle, pwrLevelForExt1(pwrGpio, rtcPad), nowMs, kSoftOffReleaseSettleMs)) {
            return;
        }
        // USB can keep the MCU powered indefinitely after latch cut. Sample faster only during release.
        delay(settle.trackingHigh ? 10 : 100);
    }
}

void armPwrExt1Wake() {
    const esp_err_t wakeErr = esp_sleep_enable_ext1_wakeup_io(1ULL << pins::kPwrButton, ESP_EXT1_WAKEUP_ANY_LOW);
    if (wakeErr == ESP_OK) {
        return;
    }
    ESP_LOGE(TAG, "Cannot arm PWR wake: %s", esp_err_to_name(wakeErr));
    ESP.restart();
    for (;;) {
    }
}

void disarmPwrExt1Wake() { (void)esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_EXT1); }

} // namespace

void batteryInit() { batteryPoll(); }

int batteryPoll() {
    const std::lock_guard pollLock(s_pollMutex);
    const int mv = readPackMilliVolts();
    const int64_t nowMs = esp_timer_get_time() / 1000;
    int availableMv = 0;
    {
        const std::lock_guard cacheLock(s_cacheMutex);
        s_cache.record(mv, nowMs);
        availableMv = s_cache.availableMv(nowMs);
    }
    if (availableMv != s_lastPublishedMv) {
        s_lastPublishedMv = availableMv;
        sseMarkDirty(kSseDevice);
    }
    if (mv == 0) {
        ESP_LOGW(TAG, "VBAT ADC failed; cached mV=%d", availableMv);
        return -1;
    }
    return batteryPctFromMilliVolts(mv);
}

int batteryMilliVolts() {
    const std::lock_guard lock(s_cacheMutex);
    return s_cache.availableMv(esp_timer_get_time() / 1000);
}

BatteryReading batteryReading() {
    const int mv = batteryMilliVolts();
    return {mv, mv > 0 ? batteryPctFromMilliVolts(mv) : -1};
}

int batteryPercent() { return batteryReading().pct; }

void batteryCutLatch() {
    digitalWrite(pins::kBatControl, LOW);
    pinMode(pins::kBatControl, OUTPUT);
    digitalWrite(pins::kBatControl, LOW);
}

void batteryHoldLatch() {
    pinMode(pins::kBatControl, OUTPUT);
    digitalWrite(pins::kBatControl, HIGH);
}

void batteryPowerOffAndSleep() {
    const gpio_num_t pwrGpio = static_cast<gpio_num_t>(pins::kPwrButton);
    const bool rtcPad = configurePwrRtcPad(pwrGpio);

    for (;;) {
        if (!softOffMayArmExt1Wake(pwrLevelForExt1(pwrGpio, rtcPad))) {
            ESP_LOGW(TAG, "PWR still LOW — cutting latch, waiting before EXT1 ANY_LOW");
            batteryCutLatch();
        }
        waitPwrSettledHigh(pwrGpio, rtcPad);
        armPwrExt1Wake();
        batteryCutLatch();
        // IDF: wake condition must be false at esp_deep_sleep_start()
        ESP_LOGI(TAG, "deep sleep arm wake=PWR mv=%d pct=%d", batteryMilliVolts(), batteryPercent());
        if (!softOffMayArmExt1Wake(pwrLevelForExt1(pwrGpio, rtcPad))) {
            ESP_LOGW(TAG, "PWR LOW at sleep entry — disarming EXT1, waiting");
            disarmPwrExt1Wake();
            continue;
        }
        esp_deep_sleep_start();
    }
}
