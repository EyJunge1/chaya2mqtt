#include <cstring>
#include <unity.h>

#include "constants.hpp"
#include "heart/history.hpp"
#include "identity/device_identity.hpp"
#include "identity/device_identity_pure.hpp"
#include "mqtt/backoff.hpp"
#include "mqtt/counter_payload.hpp"
#include "mqtt/mqtt.hpp"
#include "mqtt/mqtt_apply_pure.hpp"
#include "mqtt/mqtt_config.hpp"
#include "mqtt/mqtt_event_live_pure.hpp"
#include "mqtt/mqtt_pack.hpp"
#include "mqtt/mqtt_publish_ack.hpp"
#include "mqtt/pairing.hpp"

void test_device_id_only_created_when_missing() {
    constexpr int missing = 1;
    TEST_ASSERT_TRUE(deviceIdLoadDecision(missing, missing, "", 0) == DeviceIdLoad::Create);
    TEST_ASSERT_TRUE(deviceIdLoadDecision(0, missing, "abc123", 7) == DeviceIdLoad::UseStored);
    TEST_ASSERT_TRUE(deviceIdLoadDecision(2, missing, "abc123", 7) == DeviceIdLoad::Retry);
    TEST_ASSERT_TRUE(deviceIdLoadDecision(3, missing, "", 0) == DeviceIdLoad::Retry);
    TEST_ASSERT_TRUE(deviceIdLoadDecision(0, missing, "abc123", 6) == DeviceIdLoad::Retry);
    TEST_ASSERT_TRUE(deviceIdLoadDecision(0, missing, "xxxxxx", 7) == DeviceIdLoad::Retry);
}

void test_mqtt_topic_syntax() {
    TEST_ASSERT_TRUE(mqttTopicSyntaxOk("chaya2mqtt/a1b2c3", 128));
    TEST_ASSERT_FALSE(mqttTopicSyntaxOk("", 128));
    TEST_ASSERT_FALSE(mqttTopicSyntaxOk("bad topic", 128));
    TEST_ASSERT_FALSE(mqttTopicSyntaxOk("bad#topic", 128));
    TEST_ASSERT_FALSE(mqttTopicSyntaxOk("bad+topic", 128));
    TEST_ASSERT_FALSE(mqttTopicSyntaxOk(nullptr, 128));
}

void test_mqtt_server_syntax() {
    TEST_ASSERT_TRUE(mqttServerSyntaxOk("broker.example.com", 128));
    TEST_ASSERT_TRUE(mqttServerSyntaxOk("192.168.1.10", 128));
    TEST_ASSERT_FALSE(mqttServerSyntaxOk("bad\x7Fhost", 128));
    TEST_ASSERT_FALSE(mqttServerSyntaxOk("bad host", 128));
    TEST_ASSERT_FALSE(mqttServerSyntaxOk("broker.example.com:8883", 128));
    TEST_ASSERT_FALSE(mqttServerSyntaxOk("", 128));
}

void test_mqtt_username_syntax() {
    TEST_ASSERT_TRUE(mqttUsernameSyntaxOk("", 64));
    TEST_ASSERT_TRUE(mqttUsernameSyntaxOk("chaya", 64));
    TEST_ASSERT_FALSE(mqttUsernameSyntaxOk("bad\x01user", 64));
    TEST_ASSERT_TRUE(mqttUsernameSyntaxOk("\xc3\xbcser", 64)); // UTF-8 broker user
    TEST_ASSERT_FALSE(mqttUsernameSyntaxOk(nullptr, 64));
    char tooLong[65];
    memset(tooLong, 'a', 64);
    tooLong[64] = '\0';
    TEST_ASSERT_FALSE(mqttUsernameSyntaxOk(tooLong, 64));
}

void test_mqtt_password_syntax() {
    TEST_ASSERT_TRUE(mqttPasswordSyntaxOk("", 64));
    TEST_ASSERT_TRUE(mqttPasswordSyntaxOk("s3cret!@#", 64));
    TEST_ASSERT_FALSE(mqttPasswordSyntaxOk("bad\npass", 64));
    TEST_ASSERT_FALSE(mqttPasswordSyntaxOk("bad\x01pass", 64));
    TEST_ASSERT_FALSE(mqttPasswordSyntaxOk(nullptr, 64));
}

void test_device_id_syntax() {
    TEST_ASSERT_TRUE(deviceIdSyntaxOk("a1b2c3"));
    TEST_ASSERT_FALSE(deviceIdSyntaxOk("A1B2C3"));
    TEST_ASSERT_FALSE(deviceIdSyntaxOk("abc"));
    TEST_ASSERT_FALSE(deviceIdSyntaxOk("a1b2c3d"));
    TEST_ASSERT_FALSE(deviceIdSyntaxOk(nullptr));
}

void test_mqtt_chaya_publish_try_is_fail() {
    TEST_ASSERT_FALSE(mqttChayaPublishTryIsFail(MqttChayaPublishTry::Ok));
    TEST_ASSERT_FALSE(mqttChayaPublishTryIsFail(MqttChayaPublishTry::Retry));
    TEST_ASSERT_TRUE(mqttChayaPublishTryIsFail(MqttChayaPublishTry::Fail));
}

void test_device_id_format_from_bytes() {
    const uint8_t bytes[3] = {0xa1, 0xb2, 0xc3};
    char id[kDeviceIdBufLen]{};
    TEST_ASSERT_TRUE(deviceIdFormatFromBytes(bytes, id, sizeof(id)));
    TEST_ASSERT_EQUAL_STRING("a1b2c3", id);

    char tooSmall[kDeviceIdHexLen]{};
    TEST_ASSERT_FALSE(deviceIdFormatFromBytes(bytes, tooSmall, sizeof(tooSmall)));
    TEST_ASSERT_EQUAL_STRING("", tooSmall);

    TEST_ASSERT_FALSE(deviceIdFormatFromBytes(nullptr, id, sizeof(id)));
    TEST_ASSERT_FALSE(deviceIdFormatFromBytes(bytes, nullptr, sizeof(id)));
}

void test_device_sta_hostname_format() {
    char hostname[kDeviceStaHostnameBufLen]{};
    TEST_ASSERT_TRUE(formatDeviceStaHostname("a1b2c3", hostname, sizeof(hostname)));
    TEST_ASSERT_EQUAL_STRING("chaya2mqtt-a1b2c3", hostname);

    hostname[0] = 'x';
    TEST_ASSERT_FALSE(formatDeviceStaHostname("A1B2C3", hostname, sizeof(hostname)));
    TEST_ASSERT_EQUAL_STRING("", hostname);

    char tooSmall[kDeviceStaHostnameBufLen - 1U]{};
    TEST_ASSERT_FALSE(formatDeviceStaHostname("a1b2c3", tooSmall, sizeof(tooSmall)));
    TEST_ASSERT_EQUAL_STRING("", tooSmall);
}

void test_normalize_mqtt_port() {
    TEST_ASSERT_EQUAL_UINT16(8883, normalizeMqttPort(0));
    TEST_ASSERT_EQUAL_UINT16(8883, normalizeMqttPort(-1));
    TEST_ASSERT_EQUAL_UINT16(8883, normalizeMqttPort(70000));
    TEST_ASSERT_EQUAL_UINT16(kMqttDefaultPlainPort, normalizeMqttPort(1883));
    TEST_ASSERT_EQUAL_UINT16(65535, normalizeMqttPort(65535));
}

void test_pairing_topics() {
    MqttConfig cfg{};
    std::strncpy(cfg.partnerDeviceId, "f5e6d7", sizeof(cfg.partnerDeviceId));
    mqttApplyPairingTopicsWithIds(&cfg, "a1b2c3");
    TEST_ASSERT_EQUAL_STRING("chaya2mqtt/a1b2c3", cfg.topicPub);
    TEST_ASSERT_EQUAL_STRING("chaya2mqtt/f5e6d7", cfg.topicSub);

    cfg.partnerDeviceId[0] = '\0';
    mqttApplyPairingTopicsWithIds(&cfg, "a1b2c3");
    TEST_ASSERT_EQUAL_STRING("chaya2mqtt/a1b2c3", cfg.topicPub);
    TEST_ASSERT_EQUAL_STRING("", cfg.topicSub);
}

void test_pairing_topics_shared_id() {
    MqttConfig cfg{};
    std::strncpy(cfg.pairingDeviceId, "a1b2c3", sizeof(cfg.pairingDeviceId));
    std::strncpy(cfg.partnerDeviceId, "f5e6d7", sizeof(cfg.partnerDeviceId));
    mqttApplyPairingTopicsWithIds(&cfg, "c9d8e7");
    TEST_ASSERT_EQUAL_STRING("chaya2mqtt/a1b2c3", cfg.topicPub);
    TEST_ASSERT_EQUAL_STRING("chaya2mqtt/f5e6d7", cfg.topicSub);
    TEST_ASSERT_EQUAL_STRING("a1b2c3", mqttEffectivePairingId(cfg, "c9d8e7"));
}

void test_device_lwt_topic() {
    char topic[48]{};
    mqttFormatDeviceLwtTopic(topic, sizeof(topic), "a1b2c3");
    TEST_ASSERT_EQUAL_STRING("chaya2mqtt/a1b2c3/lwt", topic);

    topic[0] = 'x';
    mqttFormatDeviceLwtTopic(topic, sizeof(topic), "A1B2C3");
    TEST_ASSERT_EQUAL_STRING("", topic);
}

void test_sanitize_partner_and_server() {
    MqttConfig cfg{};
    TEST_ASSERT_TRUE(cfg.tls);
    std::strncpy(cfg.server, "bad host", sizeof(cfg.server));
    std::strncpy(cfg.partnerDeviceId, "A1B2C3", sizeof(cfg.partnerDeviceId));
    cfg.port = 0;
    mqttSanitizeConfigAfterLoad(cfg, "f5e6d7");
    TEST_ASSERT_EQUAL_STRING("", cfg.server);
    TEST_ASSERT_EQUAL_STRING("a1b2c3", cfg.partnerDeviceId);
    TEST_ASSERT_EQUAL_UINT16(8883, cfg.port);
    TEST_ASSERT_TRUE(cfg.tls);
    TEST_ASSERT_EQUAL_STRING("chaya2mqtt/f5e6d7", cfg.topicPub);
    TEST_ASSERT_EQUAL_STRING("chaya2mqtt/a1b2c3", cfg.topicSub);

    std::strncpy(cfg.partnerDeviceId, "f5e6d7", sizeof(cfg.partnerDeviceId));
    mqttSanitizePartnerId(cfg, "f5e6d7");
    TEST_ASSERT_EQUAL_STRING("", cfg.partnerDeviceId);

    MqttConfig pairingCfg{};
    std::strncpy(pairingCfg.pairingDeviceId, "A1B2C3", sizeof(pairingCfg.pairingDeviceId));
    std::strncpy(pairingCfg.partnerDeviceId, "f5e6d7", sizeof(pairingCfg.partnerDeviceId));
    mqttSanitizeConfigAfterLoad(pairingCfg, "c9d8e7");
    TEST_ASSERT_EQUAL_STRING("a1b2c3", pairingCfg.pairingDeviceId);
    TEST_ASSERT_EQUAL_STRING("chaya2mqtt/a1b2c3", pairingCfg.topicPub);

    std::strncpy(pairingCfg.pairingDeviceId, "c9d8e7", sizeof(pairingCfg.pairingDeviceId));
    mqttSanitizePairingId(pairingCfg, "c9d8e7");
    TEST_ASSERT_EQUAL_STRING("", pairingCfg.pairingDeviceId);

    std::strncpy(pairingCfg.pairingDeviceId, "a1b2c3", sizeof(pairingCfg.pairingDeviceId));
    std::strncpy(pairingCfg.partnerDeviceId, "a1b2c3", sizeof(pairingCfg.partnerDeviceId));
    mqttSanitizePartnerId(pairingCfg, "c9d8e7");
    TEST_ASSERT_EQUAL_STRING("", pairingCfg.partnerDeviceId);
}

void test_counter_payload_parse() {
    long v = -1;
    TEST_ASSERT_TRUE(mqttParseCounterPayload("42", 2, &v));
    TEST_ASSERT_EQUAL_INT(42, static_cast<int>(v));
    TEST_ASSERT_FALSE(mqttParseCounterPayload("", 0, &v));
    TEST_ASSERT_FALSE(mqttParseCounterPayload("12a", 3, &v));
    TEST_ASSERT_FALSE(mqttParseCounterPayload("12345678901", 11, &v));
    TEST_ASSERT_TRUE(mqttParseCounterPayload("0", 1, &v));
    TEST_ASSERT_EQUAL_INT(0, static_cast<int>(v));
}

void test_mqtt_handshake_power() {
    TEST_ASSERT_TRUE(mqttKeepHandshakeAwake(true, false, true, false));
    TEST_ASSERT_FALSE(mqttKeepHandshakeAwake(false, false, true, false)); // backoff
    TEST_ASSERT_FALSE(mqttKeepHandshakeAwake(true, true, true, false));   // CONNECTED before pending clears
    TEST_ASSERT_FALSE(mqttKeepHandshakeAwake(true, false, false, false));
    TEST_ASSERT_FALSE(mqttKeepHandshakeAwake(true, false, true, true));
}

void test_mqtt_rechecks_sta_stability_after_client_lock() {
    TEST_ASSERT_EQUAL_UINT32(0U, mqttConnectPrecheckDeferMsPure(true, true, true, true));
    // GOT_IP during the wait: link is up again, but the stability window restarted.
    TEST_ASSERT_FALSE(mqttCanStartAfterLock(false, false, false));
    TEST_ASSERT_EQUAL_UINT32(kMqttNtpRetryMs, mqttConnectPrecheckDeferMsPure(true, true, false, true));
    TEST_ASSERT_TRUE(mqttCanStartAfterLock(false, false, true));
    TEST_ASSERT_FALSE(mqttCanStartAfterLock(true, false, true));
    TEST_ASSERT_FALSE(mqttCanStartAfterLock(false, true, true));
}

void test_backoff_helpers() {
    MqttBackoffState st{};
    TEST_ASSERT_TRUE(mqttBackoffElapsed(st, 0));
    const unsigned long wait = mqttNextFailureBackoffMs(st, false);
    TEST_ASSERT_EQUAL_UINT32(kMqttBackoffInitialMs, wait);
    TEST_ASSERT_TRUE(st.currentBackoffMs > kMqttBackoffInitialMs || st.currentBackoffMs == kMqttBackoffMaxMs);

    mqttBackoffResetOnConnect(st);
    TEST_ASSERT_EQUAL_UINT32(kMqttBackoffInitialMs, st.currentBackoffMs);

    MqttBackoffState wifiSt{};
    const unsigned long wifiWait = mqttNextFailureBackoffMs(wifiSt, true);
    TEST_ASSERT_TRUE(wifiWait >= kMqttWifiLostDuringTlsBackoffMs);

    TEST_ASSERT_EQUAL_UINT32(kMqttBrokerMissingBackoffMs, mqttConnectPrecheckDeferMsPure(false, true, true, true));
    TEST_ASSERT_EQUAL_UINT32(kMqttWifiDownBackoffMs, mqttConnectPrecheckDeferMsPure(true, false, false, false));
    TEST_ASSERT_EQUAL_UINT32(kMqttNtpRetryMs, mqttConnectPrecheckDeferMsPure(true, true, false, true));
    TEST_ASSERT_EQUAL_UINT32(0U, mqttConnectPrecheckDeferMsPure(true, true, true, true));
}

bool reserveAndAttachAck(MqttPublishAckState *state, int messageId, uint32_t clientGeneration, int expectedCounter) {
    return mqttPublishAckReserve(state, clientGeneration, expectedCounter) &&
           mqttPublishAckAttach(state, messageId, clientGeneration);
}

void test_publish_ack_state() {
    MqttPublishAckState state{};
    TEST_ASSERT_TRUE(mqttPublishAckCanBegin(state));
    TEST_ASSERT_FALSE(mqttPublishAckBlocksNewPublish(state));
    TEST_ASSERT_TRUE(reserveAndAttachAck(&state, 7, 3U, 42));
    TEST_ASSERT_TRUE(mqttPublishAckIsPending(state));
    TEST_ASSERT_TRUE(mqttPublishAckBlocksNewPublish(state));
    TEST_ASSERT_FALSE(mqttPublishAckCanBegin(state));
    TEST_ASSERT_FALSE(reserveAndAttachAck(&state, 8, 3U, 42));
    TEST_ASSERT_FALSE(mqttPublishAckConfirm(&state, 8, 3U));
    TEST_ASSERT_FALSE(mqttPublishAckConfirm(&state, 7, 4U));
    TEST_ASSERT_TRUE(mqttPublishAckConfirm(&state, 7, 3U));
    TEST_ASSERT_TRUE(mqttPublishAckWasConfirmed(state, 7, 3U));
    TEST_ASSERT_EQUAL_INT(42, state.expectedCounter);
    TEST_ASSERT_FALSE(mqttPublishAckConfirm(&state, 7, 3U));
    TEST_ASSERT_FALSE(reserveAndAttachAck(&state, 9, 4U, 43));
    TEST_ASSERT_TRUE(mqttPublishAckBlocksNewPublish(state));
    TEST_ASSERT_FALSE(mqttPublishAckCanBegin(state));

    MqttPublishAckState failed{};
    TEST_ASSERT_TRUE(reserveAndAttachAck(&failed, 9, 4U, 43));
    TEST_ASSERT_FALSE(mqttPublishAckFail(&failed, 3U));
    TEST_ASSERT_TRUE(mqttPublishAckFail(&failed, 4U));
    TEST_ASSERT_FALSE(mqttPublishAckIsPending(failed));
    TEST_ASSERT_FALSE(mqttPublishAckWasConfirmed(failed, 9, 4U));
    TEST_ASSERT_TRUE(mqttPublishAckCanBegin(failed));
    TEST_ASSERT_FALSE(mqttPublishAckBlocksNewPublish(failed));

    TEST_ASSERT_TRUE(reserveAndAttachAck(&failed, 1, 0U, 10));
    TEST_ASSERT_TRUE(mqttPublishAckIsPending(failed));
    TEST_ASSERT_EQUAL_UINT32(0U, failed.clientGeneration);
    TEST_ASSERT_TRUE(mqttPublishAckFail(&failed, 0U));
    TEST_ASSERT_FALSE(mqttPublishAckIsPending(failed));
}

void test_publish_ack_begin_blocked_after_confirm() {
    MqttPublishAckState state{};
    TEST_ASSERT_TRUE(reserveAndAttachAck(&state, 5, 1U, 1));
    TEST_ASSERT_TRUE(mqttPublishAckConfirm(&state, 5, 1U));
    TEST_ASSERT_TRUE(mqttPublishAckWasConfirmed(state, 5, 1U));
    TEST_ASSERT_FALSE(reserveAndAttachAck(&state, 6, 1U, 2));
    TEST_ASSERT_TRUE(mqttPublishAckWasConfirmed(state, 5, 1U));
    TEST_ASSERT_FALSE(mqttPublishAckConfirm(&state, 5, 1U));
    TEST_ASSERT_EQUAL(static_cast<int>(MqttPublishAckStatus::Acked), static_cast<int>(state.status));
    TEST_ASSERT_TRUE(mqttPublishAckBlocksNewPublish(state));
    TEST_ASSERT_FALSE(mqttPublishAckCanBegin(state));
}

void test_mqtt_config_equality_ignores_unused_string_bytes() {
    MqttConfig edited{};
    std::strncpy(edited.password, "new", sizeof(edited.password));
    edited.password[5] = 'r';
    edited.topicSub[1] = 'x';
    PackedMqttConfigV2 packed{};
    mqttPackConfigV2(edited, &packed);
    MqttConfig loaded{};
    TEST_ASSERT_TRUE(mqttUnpackConfigV2(packed, &loaded));
    TEST_ASSERT_TRUE(mqttCfgEquals(&edited, &loaded));
    loaded.password[0] = 'N';
    TEST_ASSERT_FALSE(mqttCfgEquals(&edited, &loaded));
    loaded = edited;
    loaded.tls = !edited.tls;
    TEST_ASSERT_FALSE(mqttCfgEquals(&edited, &loaded));
    loaded = edited;
    std::strncpy(loaded.topicSub, "other", sizeof(loaded.topicSub));
    TEST_ASSERT_FALSE(mqttCfgEquals(&edited, &loaded));
}

void test_mqtt_pack_roundtrip() {
    MqttConfig cfg{};
    std::strncpy(cfg.server, "broker.example.com", sizeof(cfg.server));
    cfg.port = 1883;
    cfg.tls = false;
    std::strncpy(cfg.username, "user", sizeof(cfg.username));
    std::strncpy(cfg.password, "roundtrip", sizeof(cfg.password));
    std::strncpy(cfg.partnerDeviceId, "f5e6d7", sizeof(cfg.partnerDeviceId));
    std::strncpy(cfg.topicPub, "chaya2mqtt/a1b2c3", sizeof(cfg.topicPub));
    std::strncpy(cfg.topicSub, "chaya2mqtt/f5e6d7", sizeof(cfg.topicSub));

    PackedMqttConfigV1 pk{};
    mqttPackConfigV1(cfg, &pk);
    TEST_ASSERT_EQUAL_UINT32(kMqttCfgPackedMagic, pk.magic);

    MqttConfig out{};
    TEST_ASSERT_TRUE(mqttUnpackConfigV1(pk, &out));
    TEST_ASSERT_EQUAL_STRING("broker.example.com", out.server);
    TEST_ASSERT_EQUAL_UINT16(1883, out.port);
    TEST_ASSERT_FALSE(out.tls);
    TEST_ASSERT_EQUAL_STRING("user", out.username);
    TEST_ASSERT_EQUAL_STRING("roundtrip", out.password);
    TEST_ASSERT_EQUAL_STRING("f5e6d7", out.partnerDeviceId);
    TEST_ASSERT_EQUAL_STRING("", out.pairingDeviceId);
    TEST_ASSERT_EQUAL_STRING("", out.topicPub);
    TEST_ASSERT_EQUAL_STRING("", out.topicSub);
}

void test_mqtt_pack_v2_roundtrip() {
    MqttConfig cfg{};
    std::strncpy(cfg.server, "broker.example.com", sizeof(cfg.server));
    cfg.port = 8883;
    cfg.tls = true;
    std::strncpy(cfg.partnerDeviceId, "f5e6d7", sizeof(cfg.partnerDeviceId));
    std::strncpy(cfg.pairingDeviceId, "a1b2c3", sizeof(cfg.pairingDeviceId));

    PackedMqttConfigV2 pk{};
    mqttPackConfigV2(cfg, &pk);
    TEST_ASSERT_EQUAL_UINT32(kMqttCfgPackedMagicV2, pk.magic);

    MqttConfig out{};
    TEST_ASSERT_TRUE(mqttUnpackConfigV2(pk, &out));
    TEST_ASSERT_EQUAL_STRING("broker.example.com", out.server);
    TEST_ASSERT_EQUAL_STRING("f5e6d7", out.partnerDeviceId);
    TEST_ASSERT_EQUAL_STRING("a1b2c3", out.pairingDeviceId);
    TEST_ASSERT_EQUAL_STRING("", out.topicPub);

    pk.magic = kMqttCfgPackedMagic;
    TEST_ASSERT_FALSE(mqttUnpackConfigV2(pk, &out));
}

void test_own_topic_tx_apply() {
    TEST_ASSERT_TRUE(heartSentRemoteShouldApply(11, 10));
    TEST_ASSERT_FALSE(heartSentRemoteShouldApply(10, 10));
    TEST_ASSERT_FALSE(heartSentRemoteShouldApply(9, 10));
    TEST_ASSERT_FALSE(mqttOwnTopicTxShouldApply(11, 10, true, 11));
    TEST_ASSERT_TRUE(mqttOwnTopicTxShouldApply(12, 10, true, 11));
    TEST_ASSERT_TRUE(mqttOwnTopicTxShouldApply(11, 10, false, 11));
}

void test_mqtt_pack_reject_bad_magic() {
    MqttConfig cfg{};
    std::strncpy(cfg.server, "broker.example.com", sizeof(cfg.server));
    PackedMqttConfigV1 pk{};
    mqttPackConfigV1(cfg, &pk);
    pk.magic = 0;
    MqttConfig out{};
    TEST_ASSERT_FALSE(mqttUnpackConfigV1(pk, &out));

    PackedMqttConfigV1 unterminated{};
    unterminated.magic = kMqttCfgPackedMagic;
    std::memset(unterminated.server, 'a', sizeof(unterminated.server));
    TEST_ASSERT_FALSE(mqttUnpackConfigV1(unterminated, &out));
}

void test_mqtt_settings_apply_clear_pending() {
    TEST_ASSERT_TRUE(mqttSettingsApplyShouldClearPending(false));
    TEST_ASSERT_FALSE(mqttSettingsApplyShouldClearPending(true));
    TEST_ASSERT_TRUE(mqttSettingsApplyShouldFinish(true));
    TEST_ASSERT_FALSE(mqttSettingsApplyShouldFinish(false));
    TEST_ASSERT_FALSE(mqttSettingsApplyShouldDefer(false, false, false));
    TEST_ASSERT_TRUE(mqttSettingsApplyShouldDefer(true, false, false));
    TEST_ASSERT_TRUE(mqttSettingsApplyShouldDefer(false, true, false));
    TEST_ASSERT_TRUE(mqttSettingsApplyShouldDefer(false, false, true));
    TEST_ASSERT_FALSE(mqttSettingsApplyNothingPendingNeedsRetry(false));
    TEST_ASSERT_TRUE(mqttSettingsApplyNothingPendingNeedsRetry(true));
}

void test_publish_ack_begin_blocked_when_async_not_pending() {
    MqttPublishAckState state{};
    TEST_ASSERT_TRUE(mqttPublishAckCanBegin(state));
    TEST_ASSERT_TRUE(mqttPublishAckBeginAllowed(true, true));
    TEST_ASSERT_FALSE(mqttPublishAckBeginAllowed(true, false));
    TEST_ASSERT_FALSE(mqttPublishAckBeginAllowed(false, true));
    // Abort without a pending ACK leaves Idle/Failed (CanBegin true) but async is no longer Pending.
    TEST_ASSERT_FALSE(mqttPublishAckBeginAllowed(mqttPublishAckCanBegin(state), false));
    TEST_ASSERT_FALSE(mqttPublishAckConfirm(&state, 4, 1U));
}

void test_confirmed_ack_cannot_fail() {
    MqttPublishAckState state{};
    TEST_ASSERT_TRUE(reserveAndAttachAck(&state, 3, 1U, 9));
    TEST_ASSERT_TRUE(mqttPublishAckConfirm(&state, 3, 1U));
    TEST_ASSERT_FALSE(mqttPublishAckFail(&state, 1U));
    TEST_ASSERT_TRUE(mqttPublishAckWasConfirmed(state, 3, 1U));
}

void test_mqtt_event_is_live() {
    const void *client = reinterpret_cast<const void *>(0x100);
    const void *other = reinterpret_cast<const void *>(0x200);
    TEST_ASSERT_TRUE(mqttEventIsLive(client, client, 3U, 3U));
    TEST_ASSERT_FALSE(mqttEventIsLive(nullptr, client, 3U, 3U));
    TEST_ASSERT_FALSE(mqttEventIsLive(client, nullptr, 3U, 3U));
    TEST_ASSERT_FALSE(mqttEventIsLive(client, other, 3U, 3U));
    TEST_ASSERT_FALSE(mqttEventIsLive(client, client, 3U, 4U));
}

void test_publish_ack_reserve_attach_survives_async_abort() {
    MqttPublishAckState state{};
    TEST_ASSERT_TRUE(mqttPublishAckBeginAllowed(mqttPublishAckCanBegin(state), true));
    TEST_ASSERT_TRUE(mqttPublishAckReserve(&state, 3U, 42));
    TEST_ASSERT_TRUE(state.status == MqttPublishAckStatus::Starting);
    TEST_ASSERT_TRUE(mqttPublishAckBlocksNewPublish(state));
    TEST_ASSERT_FALSE(mqttPublishAckCanBegin(state));
    TEST_ASSERT_FALSE(mqttPublishAckIsPending(state));
    TEST_ASSERT_FALSE(mqttPublishAckTimeoutDue(mqttPublishAckIsPending(state), true, 0UL, 5000UL, 5000UL));
    TEST_ASSERT_FALSE(mqttPublishAckReserve(&state, 3U, 43));
    TEST_ASSERT_FALSE(reserveAndAttachAck(&state, 8, 3U, 43));
    TEST_ASSERT_FALSE(mqttPublishAckFailIfPending(&state, 3U));
    TEST_ASSERT_TRUE(state.status == MqttPublishAckStatus::Starting);
    // Abort without ACK fails async (BeginAllowed false) but Attach must still bind.
    TEST_ASSERT_FALSE(mqttPublishAckBeginAllowed(mqttPublishAckCanBegin(state), false));
    TEST_ASSERT_TRUE(mqttPublishAckAttach(&state, 7, 3U));
    TEST_ASSERT_TRUE(mqttPublishAckIsPending(state));
    TEST_ASSERT_EQUAL_INT(7, state.messageId);
    TEST_ASSERT_EQUAL_INT(42, state.expectedCounter);
    TEST_ASSERT_TRUE(mqttPublishAckConfirm(&state, 7, 3U));
    TEST_ASSERT_TRUE(mqttPublishAckWasConfirmed(state, 7, 3U));
}

void test_publish_ack_late_puback_during_starting() {
    MqttPublishAckState state{};
    TEST_ASSERT_TRUE(mqttPublishAckReserve(&state, 3U, 11));
    TEST_ASSERT_FALSE(mqttPublishAckConfirm(&state, 7, 3U));
    TEST_ASSERT_TRUE(state.status == MqttPublishAckStatus::Starting);
    TEST_ASSERT_FALSE(mqttPublishAckWasConfirmed(state, 7, 3U));
    TEST_ASSERT_TRUE(mqttPublishAckAttach(&state, 7, 3U));
    TEST_ASSERT_TRUE(mqttPublishAckWasConfirmed(state, 7, 3U));
    TEST_ASSERT_FALSE(mqttPublishAckIsPending(state));
}

void test_publish_ack_reserved_survives_idle_reset() {
    MqttPublishAckState starting{};
    TEST_ASSERT_TRUE(mqttPublishAckReserve(&starting, 1U, 4));
    TEST_ASSERT_TRUE(mqttPublishAckIsReserved(starting));
    TEST_ASSERT_FALSE(mqttPublishAckIsPending(starting));
    MqttPublishAckState pending{};
    TEST_ASSERT_TRUE(reserveAndAttachAck(&pending, 2, 1U, 5));
    TEST_ASSERT_TRUE(mqttPublishAckIsReserved(pending));
    MqttPublishAckState idle{};
    TEST_ASSERT_FALSE(mqttPublishAckIsReserved(idle));
    MqttPublishAckState acked{};
    TEST_ASSERT_TRUE(reserveAndAttachAck(&acked, 3, 1U, 6));
    TEST_ASSERT_TRUE(mqttPublishAckConfirm(&acked, 3, 1U));
    TEST_ASSERT_FALSE(mqttPublishAckIsReserved(acked));
}

void test_publish_ack_reserve_abort_blocks_attach() {
    MqttPublishAckState state{};
    TEST_ASSERT_TRUE(mqttPublishAckReserve(&state, 2U, 9));
    TEST_ASSERT_TRUE(mqttPublishAckFail(&state, 2U));
    TEST_ASSERT_FALSE(state.status == MqttPublishAckStatus::Starting);
    TEST_ASSERT_TRUE(mqttPublishAckCanBegin(state));
    TEST_ASSERT_FALSE(mqttPublishAckAttach(&state, 4, 2U));
    TEST_ASSERT_FALSE(mqttPublishAckConfirm(&state, 4, 2U));
}

void test_publish_ack_timeout_gen0() {
    MqttPublishAckState state{};
    TEST_ASSERT_TRUE(reserveAndAttachAck(&state, 11, 0U, 7));
    TEST_ASSERT_TRUE(mqttPublishAckIsPending(state));
    TEST_ASSERT_FALSE(mqttPublishAckTimeoutDue(true, false, 0UL, 5000UL, 5000UL));
    TEST_ASSERT_FALSE(mqttPublishAckTimeoutDue(false, true, 0UL, 5000UL, 5000UL));
    TEST_ASSERT_FALSE(mqttPublishAckTimeoutDue(true, true, 0UL, 4999UL, 5000UL));
    TEST_ASSERT_TRUE(mqttPublishAckTimeoutDue(true, true, 0UL, 5000UL, 5000UL));
    TEST_ASSERT_TRUE(mqttPublishAckFail(&state, 0U));
    TEST_ASSERT_FALSE(mqttPublishAckIsPending(state));
    TEST_ASSERT_FALSE(mqttPublishAckTimeoutDue(mqttPublishAckIsPending(state), true, 0UL, 5000UL, 5000UL));
}

void test_heart_history_tracks_mutual_days() {
    HeartHistory history{};
    uint32_t rx = 0;
    history.selectPair("", "abcdef");
    uint32_t tx = 0;
    const uint32_t first = 21000U;
    for (uint32_t day = first; day < first + 9; ++day) {
        history.update(false, ++tx, day * 86400U, false);
        history.update(true, ++rx, day * 86400U + 1U, false);
        history.update(true, ++rx, day * 86400U + 2U, false);
    }
    TEST_ASSERT_EQUAL_UINT32(27, history.total);
    TEST_ASSERT_EQUAL_UINT32(9, history.streak(first + 8));
    TEST_ASSERT_EQUAL_UINT32(9, history.streak(first + 9));
    TEST_ASSERT_EQUAL_UINT32(2, history.days[first % 7].rx);
    TEST_ASSERT_EQUAL_UINT32(first + 7, history.days[first % 7].day);
    history.update(false, ++tx, (first + 9) * 86400U, false);
    TEST_ASSERT_EQUAL_UINT32(0, history.streak(first + 10));
    history.update(true, ++rx, (first + 10) * 86400U, false);
    history.update(false, ++tx, (first + 10) * 86400U, false);
    TEST_ASSERT_EQUAL_UINT32(1, history.streak(first + 10));
    TEST_ASSERT_EQUAL_UINT32(9, history.best);
}

void test_heart_history_clock_and_pairing() {
    HeartHistory history{};
    uint32_t rx = 0;
    history.update(true, ++rx, 1800000000U, false);
    TEST_ASSERT_EQUAL_UINT32(0, history.total);
    history.selectPair("", "aabbcc");
    history.update(true, ++rx, 0, false);
    TEST_ASSERT_EQUAL_UINT32(1, history.total);
    TEST_ASSERT_EQUAL_UINT32(0, history.lastRx);
    TEST_ASSERT_TRUE(history.observeDay(21000));
    history.update(true, ++rx, 21000U * 86400U, false);
    TEST_ASSERT_FALSE(history.observeDay(21000));
    TEST_ASSERT_FALSE(history.selectPair("", "aabbcc"));
    TEST_ASSERT_EQUAL_UINT32(2, history.total);
    TEST_ASSERT_EQUAL_UINT32(21000U * 86400U, history.lastRx);
    TEST_ASSERT_TRUE(history.selectPair("", "123456"));
    TEST_ASSERT_EQUAL_UINT32(0, history.total);
    TEST_ASSERT_EQUAL_UINT32(0, history.lastRx);
    TEST_ASSERT_EQUAL_UINT32(0, history.days[0].day);
}

void test_heart_history_offline_resync() {
    HeartHistory history{};
    history.selectPair("", "abcdef");
    const uint32_t now = 21000U * 86400U;
    history.update(true, 50, now, true);
    TEST_ASSERT_EQUAL_UINT32(0, history.total);
    history.update(true, 51, now, false);
    HeartHistory restored = history;
    restored.update(true, 56, now + 86400U, true);
    restored.update(true, 56, now + 86400U, false);
    TEST_ASSERT_EQUAL_UINT32(6, restored.total);
    TEST_ASSERT_EQUAL_UINT32(now, restored.lastRx);
    TEST_ASSERT_EQUAL_UINT32(0, restored.days[1].rx);
    restored.update(true, 0, now + 86400U, false);
    TEST_ASSERT_EQUAL_UINT32(6, restored.total);
}

void test_monthly_archive() {
    HeartHistory history{};
    history.selectPair("", "abcdef");
    const uint32_t january = 1767225600U; // 2026-01-01 UTC
    history.update(true, 10, january - 1U, true);
    TEST_ASSERT_EQUAL_UINT32(0, history.monthCount);
    history.update(true, 11, january - 1U, false);
    history.update(false, 1, january, false);
    history.update(true, 15, january, true);
    history.update(true, 15, january, false);
    TEST_ASSERT_EQUAL_UINT32(2, history.monthCount);
    TEST_ASSERT_EQUAL_UINT32(672, history.latestMonth);
    TEST_ASSERT_EQUAL_UINT32(1, history.months[671 % 120].total);
    TEST_ASSERT_EQUAL_UINT32(6, history.months[672 % 120].total);
    TEST_ASSERT_EQUAL_UINT32(1, history.months[672 % 120].activity);
    history.observeDay(january / 86400U + 59U);
    TEST_ASSERT_EQUAL_UINT32(0, history.months[673 % 120].total);
    TEST_ASSERT_EQUAL_UINT32(6, history.months[674 % 120].total);
    TEST_ASSERT_EQUAL_UINT32(0, history.months[674 % 120].activity);
    history.observeDay(january / 86400U + 4000U);
    TEST_ASSERT_EQUAL_UINT32(120, history.monthCount);
    TEST_ASSERT_EQUAL_UINT32(0, history.months[671 % 120].activity);
    history.selectPair("", "123456");
    TEST_ASSERT_EQUAL_UINT32(0, history.monthCount);
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_device_id_only_created_when_missing);
    RUN_TEST(test_monthly_archive);
    RUN_TEST(test_heart_history_tracks_mutual_days);
    RUN_TEST(test_heart_history_clock_and_pairing);
    RUN_TEST(test_heart_history_offline_resync);
    RUN_TEST(test_mqtt_topic_syntax);
    RUN_TEST(test_mqtt_server_syntax);
    RUN_TEST(test_mqtt_username_syntax);
    RUN_TEST(test_mqtt_password_syntax);
    RUN_TEST(test_device_id_syntax);
    RUN_TEST(test_mqtt_chaya_publish_try_is_fail);
    RUN_TEST(test_device_id_format_from_bytes);
    RUN_TEST(test_device_sta_hostname_format);
    RUN_TEST(test_normalize_mqtt_port);
    RUN_TEST(test_pairing_topics);
    RUN_TEST(test_pairing_topics_shared_id);
    RUN_TEST(test_device_lwt_topic);
    RUN_TEST(test_sanitize_partner_and_server);
    RUN_TEST(test_counter_payload_parse);
    RUN_TEST(test_mqtt_handshake_power);
    RUN_TEST(test_mqtt_rechecks_sta_stability_after_client_lock);
    RUN_TEST(test_backoff_helpers);
    RUN_TEST(test_publish_ack_state);
    RUN_TEST(test_publish_ack_begin_blocked_after_confirm);
    RUN_TEST(test_mqtt_config_equality_ignores_unused_string_bytes);
    RUN_TEST(test_mqtt_pack_roundtrip);
    RUN_TEST(test_mqtt_pack_v2_roundtrip);
    RUN_TEST(test_own_topic_tx_apply);
    RUN_TEST(test_mqtt_pack_reject_bad_magic);
    RUN_TEST(test_mqtt_settings_apply_clear_pending);
    RUN_TEST(test_publish_ack_begin_blocked_when_async_not_pending);
    RUN_TEST(test_confirmed_ack_cannot_fail);
    RUN_TEST(test_mqtt_event_is_live);
    RUN_TEST(test_publish_ack_reserve_attach_survives_async_abort);
    RUN_TEST(test_publish_ack_late_puback_during_starting);
    RUN_TEST(test_publish_ack_reserved_survives_idle_reset);
    RUN_TEST(test_publish_ack_reserve_abort_blocks_attach);
    RUN_TEST(test_publish_ack_timeout_gen0);
    return UNITY_END();
}
