#include "mqtt.hpp"

#include "mqtt_internal.hpp"
#include "mqtt_publish_ack.hpp"

#include "async/event_types.hpp"
#include "async/system_lifecycle.hpp"
#include "async/task_handles.hpp"
#include "audio/audio.hpp"
#include "config.hpp"
#include "display/display.hpp"
#include "heart/counter.hpp"
#include "heart/counter_pure.hpp"
#include "led/led.hpp"
#include "wifi/wlan.hpp"

#include <Arduino.h>

#include "util/format_buf.hpp"

#include <climits>
#include <cstring>
#include <span>
#include <utility>

#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <mqtt_client.h>

#include "util/log_tag.hpp"

DEFINE_LOG_TAG("MQTT");

static std::atomic<bool> s_mqttPublishBlocked{false};
static portMUX_TYPE s_publishAckMux = portMUX_INITIALIZER_UNLOCKED;
static MqttPublishAckState s_publishAckState{};
static unsigned long s_publishAckStartedMs = 0;
static bool s_ackTimerArmed = false;

namespace {

enum class PublishAsyncState : uint8_t { Idle = 0, Pending = 1, Ok = 2, Fail = 3 };
std::atomic<uint8_t> s_publishAsync{std::to_underlying(PublishAsyncState::Idle)};

bool publishAckBlocksNewPublish() {
    portENTER_CRITICAL(&s_publishAckMux);
    const bool blocked = mqttPublishAckBlocksNewPublish(s_publishAckState);
    portEXIT_CRITICAL(&s_publishAckMux);
    return blocked;
}

void completePublishAsync(PublishAsyncState state) {
    uint8_t expected = std::to_underlying(PublishAsyncState::Pending);
    (void)s_publishAsync.compare_exchange_strong(expected, std::to_underlying(state), std::memory_order_acq_rel);
}

void failPendingPublishAck(uint32_t clientGeneration) {
    portENTER_CRITICAL(&s_publishAckMux);
    const bool failed = mqttPublishAckFail(&s_publishAckState, clientGeneration);
    if (failed) {
        s_ackTimerArmed = false;
        completePublishAsync(PublishAsyncState::Fail);
    }
    portEXIT_CRITICAL(&s_publishAckMux);
}

void failPendingPublishAckIfPending(uint32_t clientGeneration) {
    portENTER_CRITICAL(&s_publishAckMux);
    const bool failed = mqttPublishAckFailIfPending(&s_publishAckState, clientGeneration);
    if (failed) {
        s_ackTimerArmed = false;
        completePublishAsync(PublishAsyncState::Fail);
    }
    portEXIT_CRITICAL(&s_publishAckMux);
}

void applySuccessfulPublishSideEffects(int expected) {
    // Apply outside the ack spinlock: heart mux + SSE must not nest under it (RC-MQTT-03).
    if (!heartSentCounterApplyAfterSuccessfulPublish(expected)) {
        return;
    }
    audioRequest(AudioMsg::Kind::Tx);
    (void)displayRequest(DisplayMsg::Cmd::DrawHeart, DisplayRequestMode::Content, 0U);
}

} // namespace

bool mqttOwnPublishEchoShouldIgnore(int incoming) {
    portENTER_CRITICAL(&s_publishAckMux);
    const bool inFlight = mqttPublishAckIsReserved(s_publishAckState);
    const int expected = s_publishAckState.expectedCounter;
    portEXIT_CRITICAL(&s_publishAckMux);
    return inFlight && incoming <= expected;
}

void mqttHandlePublishedAck(int messageId, uint32_t clientGeneration) {
    int expected = 0;
    portENTER_CRITICAL(&s_publishAckMux);
    const bool confirmed = mqttPublishAckConfirm(&s_publishAckState, messageId, clientGeneration);
    if (confirmed) {
        expected = s_publishAckState.expectedCounter;
        s_ackTimerArmed = false;
        completePublishAsync(PublishAsyncState::Ok);
    }
    portEXIT_CRITICAL(&s_publishAckMux);
    if (!confirmed) {
        return;
    }
    applySuccessfulPublishSideEffects(expected);
}

void mqttAbortPendingPublish(uint32_t clientGeneration) { failPendingPublishAckIfPending(clientGeneration); }

void mqttAbortPendingPublish() {
    portENTER_CRITICAL(&s_publishAckMux);
    // Starting stays reserved so Attach can bind the message ID after publish returns.
    if (mqttPublishAckFailIfPending(&s_publishAckState, s_publishAckState.clientGeneration)) {
        s_ackTimerArmed = false;
    }
    completePublishAsync(PublishAsyncState::Fail);
    portEXIT_CRITICAL(&s_publishAckMux);
}

void mqttServicePublishAckTimeout() {
    portENTER_CRITICAL(&s_publishAckMux);
    const bool expired = mqttPublishAckTimeoutDue(mqttPublishAckIsPending(s_publishAckState), s_ackTimerArmed,
                                                  s_publishAckStartedMs, millis(), kMqttPublishAckWaitMs);
    if (expired) {
        mqttPublishAckFailIfPending(&s_publishAckState, s_publishAckState.clientGeneration);
        s_ackTimerArmed = false;
        completePublishAsync(PublishAsyncState::Fail);
    }
    portEXIT_CRITICAL(&s_publishAckMux);
    if (expired) {
        ESP_LOGW(TAG, "QoS 1 PUBACK timeout (wait_ms=%lu)", static_cast<unsigned long>(kMqttPublishAckWaitMs));
    }
}

/** Start QoS-1 publish; does not block the network task on PUBACK (STAB-04 / PERF-01). */
static MqttChayaPublishTry mqttPublishChayaLocked() {
    if (g_systemShutdownInProgress.load(std::memory_order_acquire)) {
        ESP_LOGW(TAG, "Publish skipped: shutdown in progress");
        return MqttChayaPublishTry::Fail;
    }
    if (s_mqttPublishBlocked.load(std::memory_order_acquire) || s_mqttKillCoalesce.load(std::memory_order_acquire)) {
        ESP_LOGW(TAG, "Publish skipped: broker settings changing");
        return MqttChayaPublishTry::Fail;
    }
    if (!s_connected.load(std::memory_order_acquire)) {
        ESP_LOGW(TAG, "Publish skipped: not connected");
        return MqttChayaPublishTry::Retry;
    }
    if (publishAckBlocksNewPublish()) {
        ESP_LOGW(TAG, "Publish skipped: previous QoS 1 acknowledgement pending");
        return MqttChayaPublishTry::Retry;
    }
    char topicPub[sizeof(MqttConfig::topicPub)]{};
    mqttCfgTopicPubLockedCopy(topicPub, sizeof(topicPub));

    char buf[16];
    const int cur = heartSentCounter.load(std::memory_order_relaxed);
    if (cur >= INT_MAX) {
        ESP_LOGW(TAG, "Publish skipped: heartSentCounter at maximum");
        return MqttChayaPublishTry::Fail;
    }
    const int nextVal = heartSentCounterNextPure(cur);
    static_cast<void>(formatToBuf(std::span<char>{buf}, "{}", nextVal));

    if (!mqttClientLockTimed()) {
        ESP_LOGW(TAG, "Publish skipped: mqtt client mutex timeout");
        return MqttChayaPublishTry::Retry;
    }
    const esp_mqtt_client_handle_t cli = s_client.load(std::memory_order_acquire);
    const uint32_t clientGeneration = s_clientGeneration.load(std::memory_order_acquire);
    if (cli == nullptr) {
        mqttClientUnlock();
        ESP_LOGW(TAG, "Publish skipped: mqtt client null");
        return MqttChayaPublishTry::Retry;
    }

    bool reserved = false;
    portENTER_CRITICAL(&s_publishAckMux);
    const bool canReserve =
        mqttPublishAckBeginAllowed(mqttPublishAckCanBegin(s_publishAckState), s_publishAsync.load(std::memory_order_acquire) ==
                                                                                  std::to_underlying(PublishAsyncState::Pending));
    if (canReserve) {
        reserved = mqttPublishAckReserve(&s_publishAckState, clientGeneration, nextVal);
    }
    portEXIT_CRITICAL(&s_publishAckMux);
    if (!reserved) {
        mqttClientUnlock();
        ESP_LOGW(TAG, "Publish skipped: previous QoS 1 acknowledgement pending");
        return MqttChayaPublishTry::Fail;
    }
    // Teardown must not destroy cli between reservation, publish and message-ID binding.
    const int pid = esp_mqtt_client_publish(cli, topicPub, buf, static_cast<int>(strlen(buf)), 1, 1);
    bool published = false;
    bool alreadyAcked = false;
    int expected = 0;
    if (pid >= 0) {
        portENTER_CRITICAL(&s_publishAckMux);
        const bool genOk = s_clientGeneration.load(std::memory_order_acquire) == clientGeneration;
        published = genOk && mqttPublishAckAttach(&s_publishAckState, pid, clientGeneration);
        if (published) {
            alreadyAcked = mqttPublishAckWasConfirmed(s_publishAckState, pid, clientGeneration);
            if (alreadyAcked) {
                expected = s_publishAckState.expectedCounter;
                completePublishAsync(PublishAsyncState::Ok);
            } else {
                s_publishAckStartedMs = millis();
                s_ackTimerArmed = true;
            }
        }
        portEXIT_CRITICAL(&s_publishAckMux);
    }
    mqttClientUnlock();
    if (pid < 0) {
        failPendingPublishAck(clientGeneration);
        ESP_LOGW(TAG, "Publish failed: esp_mqtt_client_publish returned %d", pid);
        return MqttChayaPublishTry::Fail;
    }
    if (!published) {
        failPendingPublishAck(clientGeneration);
        ESP_LOGW(TAG, "Publish skipped: could not begin PUBACK wait (msg_id=%d)", pid);
        return MqttChayaPublishTry::Fail;
    }
    if (alreadyAcked) {
        applySuccessfulPublishSideEffects(expected);
        ESP_LOGD(TAG, "Published chaya QoS 1 → %s payload=%s (msg_id=%d, late PUBACK)", topicPub, buf, pid);
        return MqttChayaPublishTry::Ok;
    }
    ESP_LOGD(TAG, "Published chaya QoS 1 → %s payload=%s (msg_id=%d)", topicPub, buf, pid);
    return MqttChayaPublishTry::Ok;
}

MqttChayaPublishTry mqttPublishChayaAndApplySentCounters() {
    if (g_chayaPublishMutex == nullptr) {
        return MqttChayaPublishTry::Fail;
    }
    if (xSemaphoreTake(g_chayaPublishMutex, kChayaPublishLockTimeoutTicks) != pdTRUE) {
        ESP_LOGW(TAG, "Publish skipped: chaya mutex timeout");
        return MqttChayaPublishTry::Retry;
    }
    const MqttChayaPublishTry result = mqttPublishChayaLocked();
    xSemaphoreGive(g_chayaPublishMutex);
    return result;
}

MqttChayaPublishAsync mqttRequestChayaPublishAsync() {
    if (g_systemShutdownInProgress.load(std::memory_order_acquire)) {
        mqttAbortPendingPublish();
        return MqttChayaPublishAsync::Fail;
    }
    // Never let an aborted but still reserved publish complete a subsequent request.
    portENTER_CRITICAL(&s_publishAckMux);
    const bool start = s_publishAsync.load(std::memory_order_acquire) == std::to_underlying(PublishAsyncState::Idle) &&
                       !mqttPublishAckIsReserved(s_publishAckState);
    if (start) {
        s_publishAckState = MqttPublishAckState{};
        s_publishAsync.store(std::to_underlying(PublishAsyncState::Pending), std::memory_order_release);
    }
    portEXIT_CRITICAL(&s_publishAckMux);
    if (start) {
        if (!netCmdTrySend(NetCmd::ChayaPublish)) {
            ESP_LOGW(TAG, "ChayaPublish netCmd queue full — keeping pending for retry");
            return MqttChayaPublishAsync::Pending;
        }
    }
    return mqttPollChayaPublishAsync();
}

MqttChayaPublishAsync mqttPollChayaPublishAsync() {
    switch (static_cast<PublishAsyncState>(s_publishAsync.load(std::memory_order_acquire))) {
    case PublishAsyncState::Pending:
        return MqttChayaPublishAsync::Pending;
    case PublishAsyncState::Ok:
        return MqttChayaPublishAsync::Ok;
    case PublishAsyncState::Fail:
        return MqttChayaPublishAsync::Fail;
    case PublishAsyncState::Idle:
    default:
        return MqttChayaPublishAsync::Idle;
    }
}

void mqttRunChayaPublishOnNetworkTask() {
    if (g_systemShutdownInProgress.load(std::memory_order_acquire)) {
        mqttAbortPendingPublish();
        return;
    }
    if (s_publishAsync.load(std::memory_order_acquire) != std::to_underlying(PublishAsyncState::Pending)) {
        return;
    }
    if (publishAckBlocksNewPublish()) {
        return;
    }
    // Start only — PUBACK / timeout complete Ok/Fail asynchronously (STAB-04 / PERF-01).
    if (mqttChayaPublishTryIsFail(mqttPublishChayaAndApplySentCounters())) {
        completePublishAsync(PublishAsyncState::Fail);
    }
}

bool mqttChayaPublishAsyncIsPending() {
    return s_publishAsync.load(std::memory_order_acquire) == std::to_underlying(PublishAsyncState::Pending);
}

void mqttClearChayaPublishAsync() {
    s_publishAsync.store(std::to_underlying(PublishAsyncState::Idle), std::memory_order_release);
}

bool mqttPublishBlocked() {
    return s_mqttPublishBlocked.load(std::memory_order_acquire) || s_mqttKillCoalesce.load(std::memory_order_acquire);
}

bool mqttKillClientPending() { return s_mqttKillCoalesce.load(std::memory_order_acquire); }

void mqttBeginSettingsApply() { s_mqttPublishBlocked.store(true, std::memory_order_release); }

void mqttEndSettingsApply() { s_mqttPublishBlocked.store(false, std::memory_order_release); }

ChayaSendResult chayaRequestSend() {
    if (g_systemShutdownInProgress.load(std::memory_order_acquire) || configIsApMode() || !mqttCfgIsHeartReady()) {
        return ChayaSendResult::Unavailable;
    }
    if (mqttPublishBlocked() || ledIsTxSendBusy()) {
        return ChayaSendResult::Busy;
    }
    if (!ledStartChayaSendSequence()) {
        return ChayaSendResult::Busy;
    }
    return ChayaSendResult::Started;
}
