#include <climits>
#include <unity.h>

#include "async/event_types.hpp"
#include "audio/audio_drain_pure.hpp"
#include "audio/audio_pure.hpp"
#include "battery/battery_pure.hpp"
#include "button/button_debounce_pure.hpp"
#include "button/button_soft_off_pure.hpp"
#include "config/nvs_blob_load_pure.hpp"
#include "display/display_config.hpp"
#include "display/display_link_pure.hpp"
#include "display/display_refresh_pure.hpp"
#include "display/draw_pure.hpp"
#include "display/view_state.hpp"
#include "led/led_internal.hpp"
#include "led/led_pattern_pure.hpp"

void test_battery_pct_curve() {
    TEST_ASSERT_EQUAL_INT(0, batteryPctFromMilliVolts(3200));
    TEST_ASSERT_EQUAL_INT(0, batteryPctFromMilliVolts(3300));
    TEST_ASSERT_EQUAL_INT(20, batteryPctFromMilliVolts(3700));
    TEST_ASSERT_EQUAL_INT(55, batteryPctFromMilliVolts(3900));
    TEST_ASSERT_EQUAL_INT(100, batteryPctFromMilliVolts(4200));
    TEST_ASSERT_EQUAL_INT(100, batteryPctFromMilliVolts(4300));
}

void test_battery_cache_expiry_and_recovery() {
    BatteryCache cache{};
    constexpr int64_t start = 4294967290LL;
    cache.record(0, start);
    TEST_ASSERT_EQUAL_INT(0, cache.availableMv(start));
    cache.record(3900, start);
    cache.record(0, start + kBatteryPollMs);
    TEST_ASSERT_EQUAL_INT(3900, cache.availableMv(start + 2 * kBatteryPollMs - 1));
    TEST_ASSERT_EQUAL_INT(0, cache.availableMv(start + 2 * kBatteryPollMs));
    TEST_ASSERT_TRUE(batteryCriticalLow(-1));
    TEST_ASSERT_TRUE(displayBatteryIcon(-1) == DisplayBatteryIcon::Unknown);
    cache.record(3300, start + 3 * kBatteryPollMs);
    TEST_ASSERT_EQUAL_INT(3300, cache.availableMv(start + 3 * kBatteryPollMs));
    TEST_ASSERT_EQUAL_INT(0, batteryPctFromMilliVolts(cache.availableMv(start + 3 * kBatteryPollMs)));
}

void test_battery_pack_mv_skips_zero_adc_samples() {
    constexpr int kRatio = 2;
    const int allGood[] = {2000, 2000, 2000, 2000, 2000, 2000, 2000, 2000};
    TEST_ASSERT_EQUAL_INT(4000, batteryPackMilliVoltsFromAdcSamples(allGood, kRatio));

    const int oneZero[] = {2000, 2000, 0, 2000, 2000, 2000, 2000, 2000};
    TEST_ASSERT_EQUAL_INT(4000, batteryPackMilliVoltsFromAdcSamples(oneZero, kRatio));

    const int allZero[] = {0, 0, 0, 0, 0, 0, 0, 0};
    TEST_ASSERT_EQUAL_INT(0, batteryPackMilliVoltsFromAdcSamples(allZero, kRatio));

    const int mixed[] = {1900, 0, 2100, 0};
    TEST_ASSERT_EQUAL_INT(4000, batteryPackMilliVoltsFromAdcSamples(mixed, kRatio));
}

void test_audio_quiet_hours() {
    TEST_ASSERT_FALSE(audioQuietHoursActive(12, 23, 23));
    TEST_ASSERT_TRUE(audioQuietHoursActive(23, 23, 8));
    TEST_ASSERT_TRUE(audioQuietHoursActive(2, 23, 8));
    TEST_ASSERT_FALSE(audioQuietHoursActive(12, 23, 8));
    TEST_ASSERT_TRUE(audioQuietHoursActive(14, 13, 17));
    TEST_ASSERT_FALSE(audioQuietHoursActive(17, 13, 17));
}

void test_audio_playback_gates() {
    TEST_ASSERT_FALSE(audioPlaybackAllowed(false, 70, false, 12, 23, 8));
    TEST_ASSERT_FALSE(audioPlaybackAllowed(true, 0, false, 12, 23, 8));
    TEST_ASSERT_TRUE(audioPlaybackAllowed(true, 70, false, 2, 23, 8));
    TEST_ASSERT_FALSE(audioPlaybackAllowed(true, 70, true, 2, 23, 8));
    TEST_ASSERT_TRUE(audioPlaybackAllowed(true, 70, true, 12, 23, 8));
}

void test_display_battery_colors() {
    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayBatteryColor::Red), static_cast<int>(displayBatteryColor(0)));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayBatteryColor::Red), static_cast<int>(displayBatteryColor(14)));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayBatteryColor::Yellow), static_cast<int>(displayBatteryColor(15)));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayBatteryColor::Yellow), static_cast<int>(displayBatteryColor(39)));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayBatteryColor::Black), static_cast<int>(displayBatteryColor(40)));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayBatteryColor::Black), static_cast<int>(displayBatteryColor(100)));
}

void test_display_battery_icons() {
    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayBatteryIcon::Empty), static_cast<int>(displayBatteryIcon(0)));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayBatteryIcon::Empty), static_cast<int>(displayBatteryIcon(14)));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayBatteryIcon::Low), static_cast<int>(displayBatteryIcon(15)));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayBatteryIcon::Low), static_cast<int>(displayBatteryIcon(39)));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayBatteryIcon::Medium), static_cast<int>(displayBatteryIcon(40)));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayBatteryIcon::Medium), static_cast<int>(displayBatteryIcon(79)));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayBatteryIcon::Full), static_cast<int>(displayBatteryIcon(80)));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayBatteryIcon::Full), static_cast<int>(displayBatteryIcon(100)));
}

void test_display_view_refresh_decision() {
    TEST_ASSERT_TRUE(displayViewNeedsRefresh(DisplayView::Unknown, DisplayView::ProductTitle));
    TEST_ASSERT_FALSE(displayViewNeedsRefresh(DisplayView::ProductTitle, DisplayView::ProductTitle));
    TEST_ASSERT_TRUE(displayViewNeedsRefresh(DisplayView::SetupQr, DisplayView::ProductTitle));
    TEST_ASSERT_TRUE(displayViewNeedsRefresh(DisplayView::ProductTitle, DisplayView::SetupQr));
    TEST_ASSERT_FALSE(displayViewNeedsRefresh(DisplayView::Heart, DisplayView::Heart));
    TEST_ASSERT_TRUE(displayViewNeedsRefresh(DisplayView::Heart, DisplayView::HeartCrack));
    TEST_ASSERT_TRUE(displayViewNeedsRefresh(DisplayView::HeartCrack, DisplayView::Heart));
    TEST_ASSERT_TRUE(displayViewNeedsRefresh(DisplayView::ProductTitle, DisplayView::PowerOff));
    TEST_ASSERT_FALSE(displayViewNeedsRefresh(DisplayView::PowerOff, DisplayView::PowerOff));
    TEST_ASSERT_TRUE(displayViewIsValid(DisplayView::HeartCrack));
    TEST_ASSERT_TRUE(displayViewIsValid(DisplayView::PowerOff));
    TEST_ASSERT_TRUE(displayViewIsHeartFamily(DisplayView::Heart));
    TEST_ASSERT_TRUE(displayViewIsHeartFamily(DisplayView::HeartCrack));
    TEST_ASSERT_FALSE(displayViewIsHeartFamily(DisplayView::PowerOff));
    TEST_ASSERT_TRUE(displayRefreshRequired(DisplayView::Heart, DisplayView::Heart, false));
    TEST_ASSERT_FALSE(displayRefreshRequired(DisplayView::Heart, DisplayView::Heart, true));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayView::Heart),
                          static_cast<int>(displayViewForHeartIcon(DisplayHeartIcon::Filled)));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayView::HeartCrack),
                          static_cast<int>(displayViewForHeartIcon(DisplayHeartIcon::Crack)));
}

void test_display_heart_redraw_leading_trailing() {
    constexpr unsigned long kMin = kHeartRedrawMinIntervalMs;
    TEST_ASSERT_EQUAL_UINT(20000UL, kMin);

    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayHeartRedrawDecision::SkipUnchanged),
                          static_cast<int>(displayHeartRedrawDecide(3, 1, 3, 1, false, false, 1000, 0, kMin)));

    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayHeartRedrawDecision::QueueNow),
                          static_cast<int>(displayHeartRedrawDecide(4, 1, 3, 1, false, false, 1000, 0, kMin)));

    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayHeartRedrawDecision::QueueNow),
                          static_cast<int>(displayHeartRedrawDecide(3, 1, 3, 1, true, false, 1000, 0, kMin)));

    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayHeartRedrawDecision::QueueNow),
                          static_cast<int>(displayHeartRedrawDecide(3, 1, 3, 1, false, true, 1000, 0, kMin)));

    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayHeartRedrawDecision::QueueNow),
                          static_cast<int>(displayHeartRedrawDecide(3, 1, 3, 1, false, false, 1000, 0, kMin, 0, 0, 0, 0, true)));

    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayHeartRedrawDecision::DeferPending),
                          static_cast<int>(displayHeartRedrawDecide(5, 1, 3, 1, false, false, 10000, 1000, kMin)));

    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayHeartRedrawDecision::DeferPending),
                          static_cast<int>(displayHeartRedrawDecide(3, 1, 3, 1, true, false, 10000, 1000, kMin)));

    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayHeartRedrawDecision::DeferPending),
                          static_cast<int>(displayHeartRedrawDecide(3, 1, 3, 1, false, true, 10000, 1000, kMin)));

    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayHeartRedrawDecision::QueueNow),
                          static_cast<int>(displayHeartRedrawDecide(5, 1, 3, 1, false, false, 32000, 1000, kMin)));

    // Baseline roll / cap reset: raw unchanged, shown delta dropped → must redraw.
    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayHeartRedrawDecision::QueueNow),
                          static_cast<int>(displayHeartRedrawDecide(3, 1, 3, 1, false, false, 1000, 0, kMin, 0, 0, 999, 1)));

    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayHeartRedrawDecision::DeferPending),
                          static_cast<int>(displayHeartRedrawDecide(3, 1, 3, 1, false, false, 10000, 1000, kMin, 0, 0, 999, 1)));

    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayHeartRedrawDecision::SkipUnchanged),
                          static_cast<int>(displayHeartRedrawDecide(3, 1, 3, 1, false, false, 1000, 0, kMin, 2, 1, 2, 1)));
}

void test_display_heart_redraw_wait_and_follow_up() {
    constexpr unsigned long kMin = kHeartRedrawMinIntervalMs;

    TEST_ASSERT_EQUAL_UINT(ULONG_MAX, displayHeartRedrawWaitMs(5000, 1000, kMin, false));
    TEST_ASSERT_EQUAL_UINT(0UL, displayHeartRedrawWaitMs(5000, 0, kMin, true));
    TEST_ASSERT_EQUAL_UINT(0UL, displayHeartRedrawWaitMs(35000, 1000, kMin, true));
    TEST_ASSERT_EQUAL_UINT(16000UL, displayHeartRedrawWaitMs(5000, 1000, kMin, true));

    // Race: paint used old snapshot while atomics already advanced → follow-up required.
    TEST_ASSERT_TRUE(displayHeartNeedsFollowUpRedraw(6, 2, 7, 2, false, false, false));
    TEST_ASSERT_TRUE(displayHeartNeedsFollowUpRedraw(6, 2, 6, 2, false, false, true));
    TEST_ASSERT_TRUE(displayHeartNeedsFollowUpRedraw(6, 2, 6, 2, true, false, false));
    TEST_ASSERT_TRUE(displayHeartNeedsFollowUpRedraw(6, 2, 6, 2, false, true, false));
    TEST_ASSERT_TRUE(displayHeartNeedsFollowUpRedraw(6, 2, 6, 2, false, false, false, 0, 0, 0, 0, true));
    TEST_ASSERT_FALSE(displayHeartNeedsFollowUpRedraw(6, 2, 6, 2, false, false, false));
    TEST_ASSERT_TRUE(displayHeartNeedsFollowUpRedraw(6, 2, 6, 2, false, false, false, 999, 2, 0, 2));
    TEST_ASSERT_FALSE(displayHeartNeedsFollowUpRedraw(6, 2, 6, 2, false, false, false, 3, 2, 3, 2));
}

void test_display_heart_skip_clears_pending() {
    TEST_ASSERT_TRUE(displayHeartSkipClearsPending(DisplayHeartRedrawDecision::SkipUnchanged));
    TEST_ASSERT_FALSE(displayHeartSkipClearsPending(DisplayHeartRedrawDecision::DeferPending));
    TEST_ASSERT_FALSE(displayHeartSkipClearsPending(DisplayHeartRedrawDecision::QueueNow));

    bool pending = true;
    if (displayHeartSkipClearsPending(DisplayHeartRedrawDecision::SkipUnchanged)) {
        pending = false;
    }
    TEST_ASSERT_FALSE(pending);
    TEST_ASSERT_EQUAL_UINT(ULONG_MAX, displayHeartRedrawWaitMs(35000UL, 1000UL, kHeartRedrawMinIntervalMs, pending));
}

void test_display_heart_skip_then_defer_keeps_pending() {
    TEST_ASSERT_TRUE(displayHeartSkipClearsPendingAfterReread(DisplayHeartRedrawDecision::SkipUnchanged,
                                                              DisplayHeartRedrawDecision::SkipUnchanged));
    TEST_ASSERT_FALSE(displayHeartSkipClearsPendingAfterReread(DisplayHeartRedrawDecision::SkipUnchanged,
                                                               DisplayHeartRedrawDecision::DeferPending));
    TEST_ASSERT_FALSE(displayHeartSkipClearsPendingAfterReread(DisplayHeartRedrawDecision::SkipUnchanged,
                                                               DisplayHeartRedrawDecision::QueueNow));
}

void test_display_heart_redraw_skip_then_content() {
    constexpr unsigned long kMin = kHeartRedrawMinIntervalMs;
    // BootIfChanged skip must not stamp lastEnqueueMs (stays 0). Content with
    // new RAM counters vs unpainted lastDrawn is QueueNow, not DeferPending.
    TEST_ASSERT_EQUAL_INT(
        static_cast<int>(DisplayHeartRedrawDecision::QueueNow),
        static_cast<int>(displayHeartRedrawDecide(2, 1, INT32_MIN, INT32_MIN, false, false, 1500UL, 0UL, kMin)));

    // A real refresh start stamps lastEnqueue → same Content defers for the interval.
    TEST_ASSERT_EQUAL_INT(
        static_cast<int>(DisplayHeartRedrawDecision::DeferPending),
        static_cast<int>(displayHeartRedrawDecide(2, 1, INT32_MIN, INT32_MIN, false, false, 1500UL, 1500UL, kMin)));
}

void test_led_refresh_replaces_deadline_and_preserves_hold() {
    LedRefreshState pulse{};
    pulse.begin(false);
    pulse.endAfter(100, 50);
    pulse.begin(false);
    pulse.expire(150);
    TEST_ASSERT_TRUE(pulse.wanted);
    pulse.endAfter(150, 50);
    pulse.begin(true);
    pulse.begin(false);
    pulse.endAfter(160, 10);
    pulse.expire(200);
    TEST_ASSERT_TRUE(pulse.wanted);

    pulse = {};
    pulse.begin(false);
    pulse.endAfter(UINT32_MAX - 9U, 20);
    pulse.expire(9);
    TEST_ASSERT_TRUE(pulse.wanted);
    pulse.expire(10);
    TEST_ASSERT_FALSE(pulse.wanted);
}

void test_led_refresh_end_after_respects_hold() {
    TEST_ASSERT_TRUE(ledRefreshEndAfterApplies(false));
    TEST_ASSERT_FALSE(ledRefreshEndAfterApplies(true));
}

void test_led_tx_phase_allows_send_start() {
    TEST_ASSERT_TRUE(ledTxPhaseAllowsSendStart(LedTxPhase::Idle));
    TEST_ASSERT_TRUE(ledTxPhaseAllowsSendStart(LedTxPhase::RefreshOn));
    TEST_ASSERT_TRUE(ledTxPhaseAllowsSendStart(LedTxPhase::RefreshOff));
    TEST_ASSERT_TRUE(ledTxPhaseAllowsSendStart(LedTxPhase::PatternOn));
    TEST_ASSERT_TRUE(ledTxPhaseAllowsSendStart(LedTxPhase::PatternOff));
    TEST_ASSERT_FALSE(ledTxPhaseAllowsSendStart(LedTxPhase::PreOn1));
    TEST_ASSERT_FALSE(ledTxPhaseAllowsSendStart(LedTxPhase::PublishTry));
    TEST_ASSERT_FALSE(ledTxPhaseAllowsSendStart(LedTxPhase::PostWait));
}

void test_led_tx_phase_can_finish_to_background() {
    TEST_ASSERT_TRUE(ledTxPhaseCanFinishToBackground(LedTxPhase::Idle));
    TEST_ASSERT_TRUE(ledTxPhaseCanFinishToBackground(LedTxPhase::RefreshOn));
    TEST_ASSERT_TRUE(ledTxPhaseCanFinishToBackground(LedTxPhase::PostOff2));
    TEST_ASSERT_TRUE(ledTxPhaseCanFinishToBackground(LedTxPhase::FailOff3));
    TEST_ASSERT_FALSE(ledTxPhaseCanFinishToBackground(LedTxPhase::PreOn1));
    TEST_ASSERT_FALSE(ledTxPhaseCanFinishToBackground(LedTxPhase::PublishTry));
}

void test_audio_overflow_drain_skips_same_kind() {
    TEST_ASSERT_FALSE(audioShouldPlayOverflowPending(true, AudioMsg::Kind::Tx, AudioMsg::Kind::Tx));
    TEST_ASSERT_TRUE(audioShouldPlayOverflowPending(true, AudioMsg::Kind::Tx, AudioMsg::Kind::Rx));
    TEST_ASSERT_TRUE(audioShouldPlayOverflowPending(false, AudioMsg::Kind::Tx, AudioMsg::Kind::Tx));
}

void test_display_heart_requires_sta_and_broker_only() {
    TEST_ASSERT_FALSE(displayShowsHeart(true, false));
    TEST_ASSERT_FALSE(displayShowsHeart(true, true));
    TEST_ASSERT_FALSE(displayShowsHeart(false, false));
    TEST_ASSERT_TRUE(displayShowsHeart(false, true));
}

void test_display_link_offline_grace() {
    TEST_ASSERT_EQUAL_UINT(300000UL, kDisplayOfflineGraceMs);

    DisplayLinkState st{};
    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayHeartIcon::Filled),
                          static_cast<int>(displayHeartIconDecide(false, true, true, 1000, kDisplayOfflineGraceMs, st)));
    TEST_ASSERT_EQUAL_UINT(0UL, st.outageSinceMs);

    // First unhealthy sample starts the timer but keeps the filled heart.
    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayHeartIcon::Filled),
                          static_cast<int>(displayHeartIconDecide(false, false, true, 2000, kDisplayOfflineGraceMs, st)));
    TEST_ASSERT_EQUAL_UINT(2000UL, st.outageSinceMs);

    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayHeartIcon::Filled),
                          static_cast<int>(displayHeartIconDecide(false, true, false, 100000, kDisplayOfflineGraceMs, st)));

    // Still within 5 minutes.
    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayHeartIcon::Filled),
                          static_cast<int>(displayHeartIconDecide(false, false, false, 2000 + kDisplayOfflineGraceMs - 1,
                                                                  kDisplayOfflineGraceMs, st)));

    // At/after grace → crack.
    TEST_ASSERT_EQUAL_INT(
        static_cast<int>(DisplayHeartIcon::Crack),
        static_cast<int>(displayHeartIconDecide(false, false, false, 2000 + kDisplayOfflineGraceMs, kDisplayOfflineGraceMs, st)));

    // Immediate recovery when Wi-Fi + MQTT are healthy again.
    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayHeartIcon::Filled),
                          static_cast<int>(displayHeartIconDecide(false, true, true, 2000 + kDisplayOfflineGraceMs + 5000,
                                                                  kDisplayOfflineGraceMs, st)));
    TEST_ASSERT_EQUAL_UINT(0UL, st.outageSinceMs);

    // AP mode never shows crack.
    DisplayLinkState apSt{};
    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayHeartIcon::Filled),
                          static_cast<int>(displayHeartIconDecide(true, false, false, 999999, kDisplayOfflineGraceMs, apSt)));
    TEST_ASSERT_EQUAL_UINT(0UL, apSt.outageSinceMs);
}

void test_timers_start_at_millis_zero() {
    DisplayLinkState link{};
    TEST_ASSERT_TRUE(displayHeartIconDecide(false, false, false, 0, 100, link) == DisplayHeartIcon::Filled);
    TEST_ASSERT_TRUE(displayHeartIconDecide(false, false, false, 0, 100, link) == DisplayHeartIcon::Filled);
    TEST_ASSERT_TRUE(displayHeartIconDecide(false, false, false, 100, 100, link) == DisplayHeartIcon::Crack);

    SoftOffReleaseSettle settle{};
    TEST_ASSERT_FALSE(softOffReleaseSettled(settle, 1, 0, 300));
    TEST_ASSERT_FALSE(softOffReleaseSettled(settle, 1, 299, 300));
    TEST_ASSERT_TRUE(softOffReleaseSettled(settle, 1, 300, 300));
}

void test_display_link_millis_wrap() {
    DisplayLinkState st{};
    const unsigned long nearWrap = ULONG_MAX - 1000UL;
    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayHeartIcon::Filled),
                          static_cast<int>(displayHeartIconDecide(false, false, false, nearWrap, kDisplayOfflineGraceMs, st)));
    TEST_ASSERT_EQUAL_UINT(nearWrap, st.outageSinceMs);

    // Unsigned elapsed across wrap: (500 - nearWrap) == 1501.
    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayHeartIcon::Filled),
                          static_cast<int>(displayHeartIconDecide(false, false, false, 500UL, kDisplayOfflineGraceMs, st)));

    // Force crack by setting an outage far enough in the past across the wrap.
    st.outageSinceMs = ULONG_MAX - (kDisplayOfflineGraceMs - 10UL);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(DisplayHeartIcon::Crack),
                          static_cast<int>(displayHeartIconDecide(false, false, false, 20UL, kDisplayOfflineGraceMs, st)));
}

void test_led_pattern_three_blinks() {
    LedPatternRuntime rt{};
    TEST_ASSERT_TRUE(ledPatternBegin(rt, 3, 200, 200));
    TEST_ASSERT_TRUE(rt.onPhase);
    TEST_ASSERT_EQUAL_UINT8(3, rt.onPulsesLeft);

    LedPatternAdvanceResult r = ledPatternAdvance(rt);
    TEST_ASSERT_FALSE(r.done);
    TEST_ASSERT_FALSE(r.ledOn);
    TEST_ASSERT_EQUAL_UINT16(200, r.durationMs);

    r = ledPatternAdvance(rt);
    TEST_ASSERT_FALSE(r.done);
    TEST_ASSERT_TRUE(r.ledOn);
    TEST_ASSERT_EQUAL_UINT16(200, r.durationMs);

    r = ledPatternAdvance(rt);
    TEST_ASSERT_FALSE(r.done);
    TEST_ASSERT_FALSE(r.ledOn);

    r = ledPatternAdvance(rt);
    TEST_ASSERT_FALSE(r.done);
    TEST_ASSERT_TRUE(r.ledOn);

    r = ledPatternAdvance(rt);
    TEST_ASSERT_FALSE(r.done);
    TEST_ASSERT_FALSE(r.ledOn);
    TEST_ASSERT_EQUAL_UINT16(200, r.durationMs);

    r = ledPatternAdvance(rt);
    TEST_ASSERT_TRUE(r.done);
    TEST_ASSERT_FALSE(r.ledOn);
}

void test_led_pattern_single_pulse_no_off() {
    LedPatternRuntime rt{};
    TEST_ASSERT_TRUE(ledPatternBegin(rt, 1, 150, 0));
    const LedPatternAdvanceResult r = ledPatternAdvance(rt);
    TEST_ASSERT_TRUE(r.done);
    TEST_ASSERT_FALSE(r.ledOn);
    TEST_ASSERT_EQUAL_UINT16(0, r.durationMs);
}

void test_led_pattern_normalize_zero_count() {
    uint8_t count = 0;
    uint16_t onMs = 0;
    uint16_t offMs = 50;
    ledPatternNormalize(count, onMs, offMs);
    TEST_ASSERT_EQUAL_UINT8(1, count);
    TEST_ASSERT_EQUAL_UINT16(1, onMs);
    TEST_ASSERT_EQUAL_UINT16(50, offMs);
}

void test_debounce_commits_after_stable_ms() {
    DebouncedGpioState st{};
    st.lastRawReading = 1;
    st.debouncedLevel = 1;
    st.lastDebounceChangeMs = 1000;

    debounceUpdate(st, 0, 1000, 20);
    TEST_ASSERT_EQUAL_INT(0, st.lastRawReading);
    TEST_ASSERT_EQUAL_INT(1, st.debouncedLevel);

    debounceUpdate(st, 0, 1019, 20);
    TEST_ASSERT_EQUAL_INT(1, st.debouncedLevel);

    debounceUpdate(st, 0, 1020, 20);
    TEST_ASSERT_EQUAL_INT(0, st.debouncedLevel);
}

void test_soft_off_may_arm_ext1_wake() {
    TEST_ASSERT_FALSE(softOffMayArmExt1Wake(0));
    TEST_ASSERT_TRUE(softOffMayArmExt1Wake(1));
}

void test_soft_off_release_settle() {
    SoftOffReleaseSettle st{};
    TEST_ASSERT_FALSE(softOffReleaseSettled(st, 0, 1000, 300));
    TEST_ASSERT_EQUAL_UINT(0, st.highSinceMs);

    TEST_ASSERT_FALSE(softOffReleaseSettled(st, 1, 2000, 300));
    TEST_ASSERT_EQUAL_UINT(2000, st.highSinceMs);
    TEST_ASSERT_FALSE(softOffReleaseSettled(st, 1, 2299, 300));
    TEST_ASSERT_TRUE(softOffReleaseSettled(st, 1, 2300, 300));

    TEST_ASSERT_FALSE(softOffReleaseSettled(st, 0, 2400, 300));
    TEST_ASSERT_EQUAL_UINT(0, st.highSinceMs);
    TEST_ASSERT_FALSE(softOffReleaseSettled(st, 1, 2500, 300));
    TEST_ASSERT_FALSE(softOffReleaseSettled(st, 1, 2799, 300));
    TEST_ASSERT_TRUE(softOffReleaseSettled(st, 1, 2800, 300));
}

void test_nvs_blob_load_decide() {
    TEST_ASSERT_EQUAL_INT(static_cast<int>(NvsBlobLoad::UseBlob), static_cast<int>(nvsBlobLoadDecide(12, 12)));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(NvsBlobLoad::UseDefaults), static_cast<int>(nvsBlobLoadDecide(0, 12)));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(NvsBlobLoad::UseDefaults), static_cast<int>(nvsBlobLoadDecide(4, 12)));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(NvsBlobLoad::UseDefaults), static_cast<int>(nvsBlobLoadDecide(16, 12)));
}

void test_debounce_resets_timer_on_bounce() {
    DebouncedGpioState st{};
    st.lastRawReading = 1;
    st.debouncedLevel = 1;
    st.lastDebounceChangeMs = 0;

    debounceUpdate(st, 0, 100, 20);
    debounceUpdate(st, 1, 110, 20);
    debounceUpdate(st, 0, 120, 20);
    TEST_ASSERT_EQUAL_INT(1, st.debouncedLevel);

    debounceUpdate(st, 0, 140, 20);
    TEST_ASSERT_EQUAL_INT(0, st.debouncedLevel);
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_battery_pct_curve);
    RUN_TEST(test_battery_cache_expiry_and_recovery);
    RUN_TEST(test_battery_pack_mv_skips_zero_adc_samples);
    RUN_TEST(test_audio_quiet_hours);
    RUN_TEST(test_audio_playback_gates);
    RUN_TEST(test_display_battery_colors);
    RUN_TEST(test_display_battery_icons);
    RUN_TEST(test_display_view_refresh_decision);
    RUN_TEST(test_display_heart_redraw_leading_trailing);
    RUN_TEST(test_display_heart_redraw_wait_and_follow_up);
    RUN_TEST(test_display_heart_skip_clears_pending);
    RUN_TEST(test_display_heart_skip_then_defer_keeps_pending);
    RUN_TEST(test_display_heart_redraw_skip_then_content);
    RUN_TEST(test_led_refresh_end_after_respects_hold);
    RUN_TEST(test_led_refresh_replaces_deadline_and_preserves_hold);
    RUN_TEST(test_led_tx_phase_allows_send_start);
    RUN_TEST(test_led_tx_phase_can_finish_to_background);
    RUN_TEST(test_audio_overflow_drain_skips_same_kind);
    RUN_TEST(test_display_heart_requires_sta_and_broker_only);
    RUN_TEST(test_display_link_offline_grace);
    RUN_TEST(test_timers_start_at_millis_zero);
    RUN_TEST(test_display_link_millis_wrap);
    RUN_TEST(test_led_pattern_three_blinks);
    RUN_TEST(test_led_pattern_single_pulse_no_off);
    RUN_TEST(test_led_pattern_normalize_zero_count);
    RUN_TEST(test_debounce_commits_after_stable_ms);
    RUN_TEST(test_soft_off_may_arm_ext1_wake);
    RUN_TEST(test_soft_off_release_settle);
    RUN_TEST(test_nvs_blob_load_decide);
    RUN_TEST(test_debounce_resets_timer_on_bounce);
    return UNITY_END();
}
