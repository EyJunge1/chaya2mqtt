#include <unity.h>

#include "audio/es8311_pure.hpp"
#include "button/button_soft_off_pure.hpp"
#include "display/display_refresh_pure.hpp"

void test_prepare_failure_backoff() {
    DisplayHeartRetry retry{};
    unsigned long now = ULONG_MAX - 500UL;
    const unsigned long delays[] = {1000, 2000, 4000, 8000, 16000, 32000, 60000, 60000};
    for (const auto delayMs : delays) {
        retry.failed(now);
        TEST_ASSERT_EQUAL_UINT32(delayMs, displayHeartRedrawWaitMs(now, 0, 20000, true, retry.remaining(now)));
        TEST_ASSERT_EQUAL_UINT32(1, retry.remaining(now + delayMs - 1));
        now += delayMs;
        TEST_ASSERT_EQUAL_UINT32(0, retry.remaining(now));
    }
    TEST_ASSERT_EQUAL_UINT32(19000, displayHeartRedrawWaitMs(2000, 1000, 20000, true, 1000));
    TEST_ASSERT_EQUAL_UINT32(60000, displayHeartRedrawWaitMs(21000, 1000, 20000, true, 60000));
    retry = {};
    retry.failed(now);
    TEST_ASSERT_EQUAL_UINT32(1000, retry.remaining(now));
}

void test_defer_after_final_snapshot_survives_unchanged_post() {
    std::atomic<bool> pending{false};
    int rx = 4;
    int reads = 0;
    const auto decide = [&]() { return displayHeartRedrawDecide(rx, 0, 4, 0, false, false, 2000, 1000, 20000); };
    const auto result = displayHeartResolvePending(pending, [&]() {
        const auto snapshot = decide();
        if (++reads == 2) {
            // Another producer increments RX after the last sample, before the unchanged post returns.
            ++rx;
            pending.store(decide() == DisplayHeartRedrawDecision::DeferPending, std::memory_order_release);
        }
        return snapshot;
    });
    TEST_ASSERT_TRUE(result == DisplayHeartRedrawDecision::SkipUnchanged);
    TEST_ASSERT_TRUE(pending.load());
    TEST_ASSERT_EQUAL_UINT32(19000, displayHeartRedrawWaitMs(2000, 1000, 20000, pending.load()));
}

void test_unchanged_post_consumes_old_pending_and_rechecks() {
    std::atomic<bool> pending{true};
    const auto unchanged = []() { return DisplayHeartRedrawDecision::SkipUnchanged; };
    TEST_ASSERT_TRUE(displayHeartResolvePending(pending, unchanged) == DisplayHeartRedrawDecision::SkipUnchanged);
    TEST_ASSERT_FALSE(pending.load());
    int reads = 0;
    const auto changed = displayHeartResolvePending(pending, [&]() {
        return ++reads == 1 ? DisplayHeartRedrawDecision::SkipUnchanged : DisplayHeartRedrawDecision::DeferPending;
    });
    TEST_ASSERT_TRUE(changed == DisplayHeartRedrawDecision::DeferPending);
}

void test_splash_superseded_then_requested_again() {
    DisplayViewIntent intent{};
    intent.latest.store(DisplayMsg::Cmd::DrawSplash);
    TEST_ASSERT_TRUE(intent.splashCurrent());
    intent.latest.store(DisplayMsg::Cmd::DrawHeart);
    TEST_ASSERT_FALSE(intent.splashCurrent());
    intent.latest.store(DisplayMsg::Cmd::DrawSplash);
    TEST_ASSERT_TRUE(intent.splashCurrent());
}

void test_release_timeout_never_arms_ext1() {
    SoftOffReleaseSettle settle{};
    const unsigned long start = ULONG_MAX - 100UL;
    TEST_ASSERT_TRUE(softOffCheckRelease(settle, 0, start + 14999UL, start) == SoftOffRelease::Waiting);
    TEST_ASSERT_TRUE(softOffCheckRelease(settle, 0, start + 15000UL, start) == SoftOffRelease::TimedOut);
    TEST_ASSERT_FALSE(softOffMayArmExt1Wake(0));
    TEST_ASSERT_FALSE(softOffReleaseSettled(settle, 1, 20000, 300));
    TEST_ASSERT_FALSE(softOffReleaseSettled(settle, 0, 20299, 300));
    TEST_ASSERT_FALSE(softOffReleaseSettled(settle, 1, 20300, 300));
    TEST_ASSERT_FALSE(softOffReleaseSettled(settle, 1, 20599, 300));
    TEST_ASSERT_TRUE(softOffReleaseSettled(settle, 1, 20600, 300));
}

void test_release_stable_at_deadline() {
    SoftOffReleaseSettle settle{};
    TEST_ASSERT_TRUE(softOffCheckRelease(settle, 1, 14700, 0) == SoftOffRelease::Waiting);
    TEST_ASSERT_TRUE(softOffCheckRelease(settle, 1, 15000, 0) == SoftOffRelease::Settled);
}

void test_codec_aborts_at_each_failed_write() {
    for (int failAt = 1; failAt <= 25; ++failAt) {
        int writes = 0;
        int waited = 0;
        uint8_t lastReg = 0;
        uint8_t lastValue = 0;
        const bool ok = es8311PreparePlayback(
            70,
            [&](uint8_t reg, uint8_t value) {
                lastReg = reg;
                lastValue = value;
                return ++writes != failAt;
            },
            [&](int ms) { waited += ms; });
        TEST_ASSERT_EQUAL_INT(failAt == 25, ok);
        TEST_ASSERT_EQUAL_INT(failAt == 25 ? 24 : failAt, writes);
        TEST_ASSERT_EQUAL_INT(failAt == 1 ? 0 : 20, waited);
        if (failAt == 23) {
            TEST_ASSERT_EQUAL_HEX8(0x32, lastReg);
            TEST_ASSERT_EQUAL_UINT8(178, lastValue);
        }
        if (ok) {
            TEST_ASSERT_EQUAL_HEX8(0x31, lastReg);
            TEST_ASSERT_EQUAL_UINT8(0, lastValue);
        }
    }
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_prepare_failure_backoff);
    RUN_TEST(test_defer_after_final_snapshot_survives_unchanged_post);
    RUN_TEST(test_unchanged_post_consumes_old_pending_and_rechecks);
    RUN_TEST(test_splash_superseded_then_requested_again);
    RUN_TEST(test_release_timeout_never_arms_ext1);
    RUN_TEST(test_release_stable_at_deadline);
    RUN_TEST(test_codec_aborts_at_each_failed_write);
    return UNITY_END();
}
