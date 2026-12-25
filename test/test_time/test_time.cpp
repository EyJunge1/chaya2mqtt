#include <climits>
#include <unity.h>

#include "constants.hpp"
#include "heart/counter_pure.hpp"
#include "util/time_helpers.hpp"

void test_calendar_day_since_epoch() {
    TEST_ASSERT_EQUAL_UINT32(0U, calendarDaySinceEpochUtc(0));
    TEST_ASSERT_EQUAL_UINT32(1U, calendarDaySinceEpochUtc(86400));
}

void test_deadline_helpers() {
    TEST_ASSERT_FALSE(deadlineReached(1000U, 500U, 1200U));
    TEST_ASSERT_TRUE(deadlineReached(1000U, 500U, 1500U));
    TEST_ASSERT_EQUAL_UINT32(200U, elapsedMs(1000U, 1200U));
}

void test_deadline_wraparound() {
    const uint32_t start = 0xFFFFFFF0U;
    TEST_ASSERT_FALSE(deadlineReached(start, 32U, start + 10U));
    TEST_ASSERT_TRUE(deadlineReached(start, 32U, start + 32U));
    TEST_ASSERT_EQUAL_UINT32(10U, elapsedMs(start, start + 10U));
    TEST_ASSERT_TRUE(ntpTimeLooksSynced(static_cast<time_t>(1700000001)));
    TEST_ASSERT_FALSE(ntpTimeLooksSynced(static_cast<time_t>(1000)));
}

void test_counter_delta_and_cap() {
    TEST_ASSERT_EQUAL_INT(0, heartCounterDeltaPure(5, 10));
    TEST_ASSERT_EQUAL_INT(7, heartCounterDeltaPure(17, 10));
    TEST_ASSERT_EQUAL_INT(INT_MAX, heartCounterDeltaPure(INT_MAX, INT_MIN));
    TEST_ASSERT_EQUAL_INT(0, heartCounterDeltaPure(INT_MIN, INT_MAX));
    TEST_ASSERT_EQUAL_INT(999, heartCounterShownDeltaPure(1009, 10));
    TEST_ASSERT_TRUE(heartCounterShouldShowPlusPure(1010, 10));
    TEST_ASSERT_FALSE(heartCounterShouldShowPlusPure(1009, 10));
    TEST_ASSERT_EQUAL_INT(INT_MAX, heartSentCounterNextPure(INT_MAX));
    TEST_ASSERT_EQUAL_INT(1, heartSentCounterNextPure(0));
    TEST_ASSERT_TRUE(heartSentRemoteShouldApply(5, 4));
    TEST_ASSERT_FALSE(heartSentRemoteShouldApply(4, 4));
}

void test_late_puback_preserves_newer_sibling_counter() {
    int current = 42;
    TEST_ASSERT_TRUE(heartSentApplyIfAllowed(&current, 40, false, false));
    TEST_ASSERT_EQUAL_INT(42, current);
    TEST_ASSERT_EQUAL_INT(43, heartSentCounterNextPure(current));
}

void test_heart_apply_allowed() {
    TEST_ASSERT_TRUE(heartApplyAllowed(false, false));
    TEST_ASSERT_FALSE(heartApplyAllowed(true, false));
    TEST_ASSERT_FALSE(heartApplyAllowed(false, true));
    TEST_ASSERT_FALSE(heartApplyAllowed(true, true));

    int dest = 7;
    TEST_ASSERT_TRUE(heartSentApplyIfAllowed(&dest, 11, false, false));
    TEST_ASSERT_EQUAL_INT(11, dest);
    dest = 7;
    TEST_ASSERT_FALSE(heartSentApplyIfAllowed(&dest, 11, true, false));
    TEST_ASSERT_EQUAL_INT(7, dest);
    TEST_ASSERT_FALSE(heartSentApplyIfAllowed(&dest, 11, false, true));
    TEST_ASSERT_EQUAL_INT(7, dest);
    TEST_ASSERT_FALSE(heartSentApplyIfAllowed(nullptr, 11, false, false));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_calendar_day_since_epoch);
    RUN_TEST(test_deadline_helpers);
    RUN_TEST(test_deadline_wraparound);
    RUN_TEST(test_counter_delta_and_cap);
    RUN_TEST(test_heart_apply_allowed);
    RUN_TEST(test_late_puback_preserves_newer_sibling_counter);
    return UNITY_END();
}
