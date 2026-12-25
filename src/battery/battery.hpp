#pragma once

void batteryInit();
/** Returns the fresh percentage or -1 on failure, never a cached value. */
auto batteryPoll() -> int;

struct BatteryReading {
    int mv;  // 0 if unavailable
    int pct; // -1 if unavailable
};

auto batteryReading() -> BatteryReading;

auto batteryMilliVolts() -> int;
auto batteryPercent() -> int;

/** Drive BAT_Control LOW (cut LiPo latch). Safe to call more than once. */
void batteryCutLatch();

/** Drive BAT_Control HIGH so the LiPo latch stays closed (soft-off abort). */
void batteryHoldLatch();

/**
 * Arm active-low PWR wake (EXT1 ANY_LOW) only when PWR is stably not LOW, cut the
 * LiPo latch, and enter deep sleep when USB still supplies power.
 * Caller must wait for PWR release and flush persistent state first.
 */
void batteryPowerOffAndSleep();
