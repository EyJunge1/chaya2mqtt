#include "led.hpp"

#include "led_config.hpp"
#include "led_internal.hpp"
#include "led_pattern_pure.hpp"

#include "button/button.hpp"
#include "config/app_config.hpp"
#include "mqtt/mqtt.hpp"

#include <Arduino.h>
#include <cstdint>
#include <mutex>
#include <utility>

#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "util/log_tag.hpp"

DEFINE_LOG_TAG("LED");

std::atomic<LedTxPhase> ledTxPhase{LedTxPhase::Idle};
unsigned long ledPhaseStartMs = 0;
unsigned long ledPhaseDurationMs = 0;

static std::mutex s_refreshMutex;
static LedRefreshState s_refresh{};

static bool refreshWanted() {
    const std::lock_guard lock(s_refreshMutex);
    return s_refresh.wanted;
}

static constexpr uint8_t kNoPreset = 0xff;
static std::atomic<uint8_t> s_pendingPreset{kNoPreset};
static std::atomic<bool> s_sendWanted{false};
static std::atomic<bool> s_applyEnabledWanted{false};
static LedPatternRuntime s_patternRt{};

static bool ledIsRefreshPhase(LedTxPhase p) { return p == LedTxPhase::RefreshOn || p == LedTxPhase::RefreshOff; }

static bool ledIsPatternPhase(LedTxPhase p) { return p == LedTxPhase::PatternOn || p == LedTxPhase::PatternOff; }

static LedBlinkPattern ledPresetToPattern(LedPreset preset);

static bool startPatternFromQueue() {
    if (!ledTxPhaseAllowsSendStart(ledTxPhase.load(std::memory_order_relaxed))) {
        return false;
    }
    const auto preset = s_pendingPreset.exchange(kNoPreset);
    if (preset == kNoPreset) {
        return false;
    }
    // Only the button task changes phase. Producers replace a complete preset, never individual timings.
    const auto pattern = ledPresetToPattern(static_cast<LedPreset>(preset));
    ledPatternBegin(s_patternRt, pattern.count, pattern.onMs, pattern.offMs);
    ledTxPhase.store(LedTxPhase::PatternOn, std::memory_order_release);
    ledOutput(HIGH);
    armLedPhase(s_patternRt.onMs);
    return true;
}

static bool ledTxPhaseCas(LedTxPhase from, LedTxPhase to) {
    LedTxPhase expected = from;
    return ledTxPhase.compare_exchange_strong(expected, to, std::memory_order_acq_rel, std::memory_order_relaxed);
}

static void startRefreshIfIdle() {
    if (ledTxPhaseCas(LedTxPhase::Idle, LedTxPhase::RefreshOn)) {
        ledOutput(HIGH);
        armLedPhase(kLedRefreshPulseMs);
    }
}

void ledRefreshPulseBegin() {
    {
        const std::lock_guard lock(s_refreshMutex);
        s_refresh.begin(false);
    }
    buttonNotifyTask();
}

void ledRefreshPulseHold() {
    {
        const std::lock_guard lock(s_refreshMutex);
        s_refresh.begin(true);
    }
    buttonNotifyTask();
}

void ledRefreshPulseEnd() {
    {
        const std::lock_guard lock(s_refreshMutex);
        s_refresh = {};
    }
    buttonNotifyTask();
}

void ledRefreshPulseEndAfter(unsigned long durationMs) {
    {
        const std::lock_guard lock(s_refreshMutex);
        s_refresh.endAfter(millis(), durationMs);
    }
    buttonNotifyTask();
}

void armLedPhase(unsigned long durationMs) {
    ledPhaseStartMs = millis();
    ledPhaseDurationMs = durationMs;
}

void ledOutputForced(int level) {
    // Header user LED is active-low: HIGH in the state machine means "on".
    digitalWrite(kButtonLedPin, level == HIGH ? LOW : HIGH);
}

void ledOutput(int level) {
    if (!configGetLedEnabled()) {
        ledOutputForced(LOW);
        return;
    }
    ledOutputForced(level);
}

void ledInit() {
    pinMode(kButtonLedPin, OUTPUT);
    ledOutput(LOW); // active-low LED off
}

void ledApplyEnabled() {
    s_applyEnabledWanted.store(true, std::memory_order_release);
    buttonNotifyTask();
}

bool ledActivityActive() { return ledTxPhase.load(std::memory_order_relaxed) != LedTxPhase::Idle; }

bool ledIsActivityActive() { return ledActivityActive(); }

bool ledTxBusy() {
    const LedTxPhase p = ledTxPhase.load(std::memory_order_relaxed);
    return p != LedTxPhase::Idle && !ledIsRefreshPhase(p) && !ledIsPatternPhase(p);
}

bool ledIsTxSendBusy() { return s_sendWanted.load(std::memory_order_acquire) || ledTxBusy(); }

static LedBlinkPattern ledPresetToPattern(LedPreset preset) {
    switch (preset) {
    case LedPreset::Boot:
        return {kLedPresetBootCount, kLedPresetBootOnMs, kLedPresetBootOffMs};
    case LedPreset::WifiUp:
        return {kLedPresetWifiUpCount, kLedPresetWifiUpOnMs, kLedPresetWifiUpOffMs};
    case LedPreset::MqttUp:
        return {kLedPresetMqttUpCount, kLedPresetMqttUpOnMs, kLedPresetMqttUpOffMs};
    case LedPreset::LinkDown:
        return {kLedPresetLinkDownCount, kLedPresetLinkDownOnMs, kLedPresetLinkDownOffMs};
    case LedPreset::SoftOff:
        return {kLedPresetSoftOffCount, kLedPresetSoftOffOnMs, kLedPresetSoftOffOffMs};
    }
    return {kLedPresetBootCount, kLedPresetBootOnMs, kLedPresetBootOffMs};
}

void ledPlayPreset(LedPreset preset) {
    s_pendingPreset.store(std::to_underlying(preset));
    buttonNotifyTask();
}

static void ledPlayPatternBlocking(LedBlinkPattern pattern) {
    if (!configGetLedEnabled()) {
        ledOutput(LOW);
        return;
    }
    ledPatternNormalize(pattern.count, pattern.onMs, pattern.offMs);
    for (uint8_t i = 0; i < pattern.count; i++) {
        ledOutput(HIGH);
        vTaskDelay(pdMS_TO_TICKS(pattern.onMs));
        ledOutput(LOW);
        if (pattern.offMs > 0) {
            vTaskDelay(pdMS_TO_TICKS(pattern.offMs));
        }
    }
}

void ledPlayPresetBlocking(LedPreset preset) { ledPlayPatternBlocking(ledPresetToPattern(preset)); }

struct LedPhaseRow {
    LedTxPhase from;
    int ledLevel;
    LedTxPhase next;
    unsigned long durationMs;
};

static constexpr LedPhaseRow kLedPhaseRows[] = {
    {LedTxPhase::PreOn1, LOW, LedTxPhase::PreOff1, kLedSequenceStepMs},
    {LedTxPhase::PreOff1, HIGH, LedTxPhase::PreOn2, kLedSequenceStepMs},
    {LedTxPhase::PreOn2, LOW, LedTxPhase::PreOff2, kLedSequenceStepMs},
    {LedTxPhase::PostWait, HIGH, LedTxPhase::PostOn1, kLedSequenceStepMs},
    {LedTxPhase::PostOn1, LOW, LedTxPhase::PostOff1, kLedSequenceStepMs},
    {LedTxPhase::PostOff1, HIGH, LedTxPhase::PostOn2, kLedSequenceStepMs},
    {LedTxPhase::PostOn2, LOW, LedTxPhase::PostOff2, kLedSequenceStepMs},
    {LedTxPhase::FailOn1, LOW, LedTxPhase::FailOff1, kFailFlashMs},
    {LedTxPhase::FailOff1, HIGH, LedTxPhase::FailOn2, kFailFlashMs},
    {LedTxPhase::FailOn2, LOW, LedTxPhase::FailOff2, kFailFlashMs},
    {LedTxPhase::FailOff2, HIGH, LedTxPhase::FailOn3, kFailFlashMs},
    {LedTxPhase::FailOn3, LOW, LedTxPhase::FailOff3, kFailFlashMs},
};

bool startMqttSendLedSequence() {
    LedTxPhase expected = ledTxPhase.load(std::memory_order_relaxed);
    while (ledTxPhaseAllowsSendStart(expected)) {
        if (ledTxPhase.compare_exchange_strong(expected, LedTxPhase::PreOn1, std::memory_order_acq_rel,
                                               std::memory_order_relaxed)) {
            ESP_LOGI(TAG, "Chaya send: MQTT TX LED sequence");
            s_pendingPreset.store(kNoPreset);
            ledOutput(HIGH);
            armLedPhase(kLedSequenceStepMs);
            return true;
        }
    }
    return false;
}

static bool startSendIfWanted() { return s_sendWanted.load(std::memory_order_acquire) && startMqttSendLedSequence(); }

void ledCancelChayaSend() {
    s_sendWanted.store(false, std::memory_order_release);
    ledTxPhase.store(LedTxPhase::Idle, std::memory_order_release);
    ledOutput(LOW);
}

bool ledStartChayaSendSequence() {
    if (ledIsTxSendBusy()) {
        return false;
    }
    const LedTxPhase phase = ledTxPhase.load(std::memory_order_relaxed);
    if (!ledTxPhaseAllowsSendStart(phase)) {
        return false;
    }
    bool expected = false;
    if (!s_sendWanted.compare_exchange_strong(expected, true, std::memory_order_acq_rel, std::memory_order_relaxed)) {
        return false;
    }
    buttonNotifyTask();
    return true;
}

static void finishToIdleOrBackground() {
    if (startSendIfWanted()) {
        return;
    }
    if (startPatternFromQueue()) {
        return;
    }
    LedTxPhase expected = ledTxPhase.load(std::memory_order_relaxed);
    if (!ledTxPhaseCanFinishToBackground(expected)) {
        return;
    }
    if (refreshWanted()) {
        if (ledTxPhase.compare_exchange_strong(expected, LedTxPhase::RefreshOn, std::memory_order_acq_rel,
                                               std::memory_order_relaxed)) {
            ledOutput(HIGH);
            armLedPhase(kLedRefreshPulseMs);
        }
        return;
    }
    if (ledTxPhaseCas(expected, LedTxPhase::Idle)) {
        ledOutput(LOW); // A zero-off preset finishes directly from PatternOn.
    }
}

void advanceLedSequence() {
    // Settings toggle: off forces dark; on must not leave the pin stuck low forever
    // (disable used ledOutputForced, which bypasses the normal state machine).
    if (s_applyEnabledWanted.exchange(false, std::memory_order_acq_rel)) {
        if (!configGetLedEnabled()) {
            ledOutputForced(LOW);
        } else {
            // Idle is dark — short blink confirms the LED is enabled again.
            ledPlayPreset(LedPreset::MqttUp);
        }
    }

    {
        const std::lock_guard lock(s_refreshMutex);
        s_refresh.expire(millis());
    }

    // TX preempts pattern and refresh; armLedPhase/ledOutput stay on this task.
    if (startSendIfWanted()) {
        return;
    }

    const LedTxPhase phaseNow = ledTxPhase.load(std::memory_order_relaxed);

    if (ledIsPatternPhase(phaseNow) && s_pendingPreset.load() != kNoPreset) {
        (void)startPatternFromQueue();
        return;
    }

    if (ledIsRefreshPhase(phaseNow) && s_pendingPreset.load() != kNoPreset) {
        (void)startPatternFromQueue();
        return;
    }

    if (phaseNow == LedTxPhase::Idle) {
        if (startPatternFromQueue()) {
            return;
        }
        if (refreshWanted()) {
            startRefreshIfIdle();
        }
        return;
    }

    const unsigned long now = millis();
    if (now - ledPhaseStartMs < ledPhaseDurationMs) {
        return;
    }

    if (ledIsPatternPhase(phaseNow)) {
        const LedPatternAdvanceResult r = ledPatternAdvance(s_patternRt);
        if (r.done) {
            finishToIdleOrBackground();
            return;
        }
        const LedTxPhase next = r.ledOn ? LedTxPhase::PatternOn : LedTxPhase::PatternOff;
        if (!ledTxPhaseCas(phaseNow, next)) {
            return;
        }
        ledOutput(r.ledOn ? HIGH : LOW);
        armLedPhase(r.durationMs);
        return;
    }

    for (const LedPhaseRow &row : kLedPhaseRows) {
        if (ledTxPhase.load(std::memory_order_relaxed) == row.from) {
            ledOutput(row.ledLevel);
            ledTxPhase.store(row.next, std::memory_order_relaxed);
            armLedPhase(row.durationMs);
            return;
        }
    }

    switch (ledTxPhase.load(std::memory_order_relaxed)) {
    case LedTxPhase::PreOff2:
        ledTxPhase.store(LedTxPhase::PublishTry, std::memory_order_relaxed);
        armLedPhase(0);
        break;

    case LedTxPhase::PublishTry: {
        const MqttChayaPublishAsync st = mqttRequestChayaPublishAsync();
        if (st == MqttChayaPublishAsync::Pending || st == MqttChayaPublishAsync::Idle) {
            // Stay in PublishTry; short poll so button/PWR keep running (STAB-02).
            armLedPhase(50);
            break;
        }
        mqttClearChayaPublishAsync();
        if (st == MqttChayaPublishAsync::Ok) {
            ESP_LOGI(TAG, "MQTT message acknowledged by broker");
            ledTxPhase.store(LedTxPhase::PostWait, std::memory_order_relaxed);
            armLedPhase(kPostPublishWaitMs);
        } else {
            ESP_LOGW(TAG, "MQTT publish was not acknowledged");
            ledOutput(HIGH);
            ledTxPhase.store(LedTxPhase::FailOn1, std::memory_order_relaxed);
            armLedPhase(kFailFlashMs);
        }
        break;
    }

    case LedTxPhase::PostOff2:
    case LedTxPhase::FailOff3:
        // Drop the reservation only after the send sequence ends (single-flight).
        s_sendWanted.store(false, std::memory_order_release);
        finishToIdleOrBackground();
        break;

    case LedTxPhase::RefreshOn:
        if (s_pendingPreset.load() != kNoPreset) {
            (void)startPatternFromQueue();
            break;
        }
        if (!refreshWanted()) {
            if (ledTxPhaseCas(LedTxPhase::RefreshOn, LedTxPhase::Idle)) {
                ledOutput(LOW);
            }
            break;
        }
        if (ledTxPhaseCas(LedTxPhase::RefreshOn, LedTxPhase::RefreshOff)) {
            ledOutput(LOW);
            armLedPhase(kLedRefreshPulseMs);
        }
        break;

    case LedTxPhase::RefreshOff:
        if (s_pendingPreset.load() != kNoPreset) {
            (void)startPatternFromQueue();
            break;
        }
        if (!refreshWanted()) {
            if (ledTxPhaseCas(LedTxPhase::RefreshOff, LedTxPhase::Idle)) {
                ledOutput(LOW);
            }
            break;
        }
        if (ledTxPhaseCas(LedTxPhase::RefreshOff, LedTxPhase::RefreshOn)) {
            ledOutput(HIGH);
            armLedPhase(kLedRefreshPulseMs);
        }
        break;

    default:
        break;
    }
}
