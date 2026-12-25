#pragma once

#include <atomic>
#include <cstdint>
#include <ctime>

#include "history.hpp"
#include "util/time_helpers.hpp"

/** Last MQTT sub value (NVS chaya). */
extern std::atomic<int> heartCounter;
/** Successful TX count; next publish sends this + 1 (NVS chaya). */
extern std::atomic<int> heartSentCounter;
/** Display baseline for RX / TX (NVS); delta shown = raw − baseline, capped. */
extern std::atomic<int> counterBaseline;
extern std::atomic<int> sentCountBaseline;

auto heartDisplayRxDelta() -> int;
auto heartDisplayTxDelta() -> int;

/** Update remote counter and apply publish-side TX increment under display mux. */
auto heartCounterStoreFromRemote(int value, bool retained) -> bool;
auto heartSentCounterApplyAfterSuccessfulPublish(int expected) -> bool;
/** Sibling / retain TX on the own pairing topic: apply only when incoming > local TX. */
auto heartSentCounterStoreFromRemoteIfGreater(int value, bool retained) -> bool;

struct HeartCounterDrawSnapshot {
    int heartCounterRaw{};
    int counterBaselineRaw{};
    int heartSentCounterRaw{};
    int sentCountBaselineRaw{};
    int batteryPercent{};
    uint8_t batteryIcon{};
};
void heartCounterFillDrawSnapshot(HeartCounterDrawSnapshot *out);
struct HeartSnapshot {
    int rx{};
    int tx{};
    uint32_t revision{};
    uint32_t today{};
    HeartHistory history{};
};
void heartSnapshot(HeartSnapshot &out);
void heartSelectPair(const char *own, const char *partner);
void heartCheckDay();

void loadHeartCounter();
void counterSuspendNvsSavesForFactoryReset();
/** Undo suspend if factory reset aborts after the EPD wait (OTA raced in). */
void counterResumeNvsSavesAfterFactoryResetAbort();
/** Debounced save for RX + TX (≥30 s). */
void maybeSaveAllHeartCounters();
/** Debounced save for TX only (e.g. after successful publish ack). */
void maybeSaveHeartSentCounter();
/** Immediate flush of RX + TX if dirty (shutdown / factory / OTA). */
void flushAllHeartCountersIfDirty();

void maybePeriodicallyResetCounters();
void maybeResetDisplayBaselinesWhenCapped();

/** RAM reset after factory NVS wipe (no flush — namespace gone). */
void counterResetRamAfterFactoryClear();
