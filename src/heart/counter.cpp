#include "counter.hpp"
#include "counter_internal.hpp"
#include "counter_pure.hpp"

#include "async/sse_dirty.hpp"
#include "async/system_lifecycle.hpp"
#include "config/app_config.hpp"

#include <Arduino.h>
#include <atomic>
#include <freertos/portmacro.h>

portMUX_TYPE s_heartDisplayMux = portMUX_INITIALIZER_UNLOCKED;
std::atomic<uint32_t> s_lastResetCalendarDayUtc{UINT32_MAX};

std::atomic<int> heartCounter{0};
std::atomic<int> heartSentCounter{0};
std::atomic<int> counterBaseline{0};
std::atomic<int> sentCountBaseline{0};

static int heartDisplayDelta(std::atomic<int> &counter, std::atomic<int> &baseline) {
    portENTER_CRITICAL(&s_heartDisplayMux);
    const int c = counter.load(std::memory_order_relaxed);
    const int b = baseline.load(std::memory_order_relaxed);
    portEXIT_CRITICAL(&s_heartDisplayMux);
    return heartCounterDeltaPure(c, b);
}

int heartDisplayRxDelta() { return heartDisplayDelta(heartCounter, counterBaseline); }

int heartDisplayTxDelta() { return heartDisplayDelta(heartSentCounter, sentCountBaseline); }

HeartHistory s_heartHistory{};
uint32_t s_historyRevision = 0;
static uint32_t s_today = 0;

static auto syncedUtc() -> uint32_t {
    const time_t now = time(nullptr);
    return ntpTimeLooksSynced(now) && std::cmp_less_equal(now, UINT32_MAX) ? static_cast<uint32_t>(now) : 0U;
}

void heartSelectPair(const char *own, const char *partner) {
    portENTER_CRITICAL(&s_heartDisplayMux);
    if (s_heartHistory.selectPair(own, partner)) {
        s_heartHistory.observeDay(s_today);
        ++s_historyRevision;
    }
    portEXIT_CRITICAL(&s_heartDisplayMux);
}

void heartCheckDay() {
    const uint32_t today = syncedUtc() / 86400U;
    portENTER_CRITICAL(&s_heartDisplayMux);
    const bool changed = today != s_today;
    if (changed) {
        s_today = today;
        s_heartHistory.observeDay(today);
        ++s_historyRevision;
    }
    portEXIT_CRITICAL(&s_heartDisplayMux);
    if (changed)
        sseMarkDirty(kSseChaya);
}

bool heartCounterStoreFromRemote(int value, bool retained) {
    const uint32_t now = syncedUtc();
    portENTER_CRITICAL(&s_heartDisplayMux);
    const bool changed = heartApplyAllowed(g_systemShutdownInProgress.load(std::memory_order_acquire),
                                           g_chayaNvsWritesSuspended.load(std::memory_order_acquire)) &&
                         heartCounter.load(std::memory_order_relaxed) != value;
    if (changed) {
        s_heartHistory.update(true, static_cast<uint32_t>(value), now, retained);
        ++s_historyRevision;
        heartCounter.store(value, std::memory_order_relaxed);
    }
    portEXIT_CRITICAL(&s_heartDisplayMux);
    if (changed) {
        sseMarkDirty(kSseChaya);
    }
    return changed;
}

bool heartSentCounterApplyAfterSuccessfulPublish(int expected) {
    const uint32_t now = syncedUtc();
    bool applied = false;
    portENTER_CRITICAL(&s_heartDisplayMux);
    int next = heartSentCounter.load(std::memory_order_relaxed);
    if (heartSentApplyIfAllowed(&next, expected, g_systemShutdownInProgress.load(std::memory_order_acquire),
                                g_chayaNvsWritesSuspended.load(std::memory_order_acquire))) {
        if (next > heartSentCounter.load(std::memory_order_relaxed)) {
            s_heartHistory.update(false, static_cast<uint32_t>(next), now, false);
            ++s_historyRevision;
        }
        heartSentCounter.store(next, std::memory_order_relaxed);
        applied = true;
    }
    portEXIT_CRITICAL(&s_heartDisplayMux);
    if (applied) {
        sseMarkDirty(kSseChaya);
    }
    return applied;
}

bool heartSentCounterStoreFromRemoteIfGreater(int value, bool retained) {
    const uint32_t now = syncedUtc();
    bool applied = false;
    portENTER_CRITICAL(&s_heartDisplayMux);
    const int current = heartSentCounter.load(std::memory_order_relaxed);
    if (heartApplyAllowed(g_systemShutdownInProgress.load(std::memory_order_acquire),
                          g_chayaNvsWritesSuspended.load(std::memory_order_acquire)) &&
        heartSentRemoteShouldApply(value, current)) {
        s_heartHistory.update(false, static_cast<uint32_t>(value), now, retained);
        ++s_historyRevision;
        heartSentCounter.store(value, std::memory_order_relaxed);
        applied = true;
    }
    portEXIT_CRITICAL(&s_heartDisplayMux);
    if (applied) {
        sseMarkDirty(kSseChaya);
    }
    return applied;
}

void heartCounterFillDrawSnapshot(HeartCounterDrawSnapshot *out) {
    if (out == nullptr) {
        return;
    }
    portENTER_CRITICAL(&s_heartDisplayMux);
    out->heartCounterRaw = heartCounter.load(std::memory_order_relaxed);
    out->counterBaselineRaw = counterBaseline.load(std::memory_order_relaxed);
    out->heartSentCounterRaw = heartSentCounter.load(std::memory_order_relaxed);
    out->sentCountBaselineRaw = sentCountBaseline.load(std::memory_order_relaxed);
    portEXIT_CRITICAL(&s_heartDisplayMux);
}

void heartSnapshot(HeartSnapshot &out) {
    portENTER_CRITICAL(&s_heartDisplayMux);
    out.rx = heartCounterDeltaPure(heartCounter.load(std::memory_order_relaxed), counterBaseline.load(std::memory_order_relaxed));
    out.tx = heartCounterDeltaPure(heartSentCounter.load(std::memory_order_relaxed),
                                   sentCountBaseline.load(std::memory_order_relaxed));
    out.revision = s_historyRevision;
    out.today = s_today;
    out.history = s_heartHistory;
    portEXIT_CRITICAL(&s_heartDisplayMux);
}

namespace {
void counterResetAtomics() {
    portENTER_CRITICAL(&s_heartDisplayMux);
    s_heartHistory = {};
    ++s_historyRevision;
    heartCounter.store(0, std::memory_order_relaxed);
    heartSentCounter.store(0, std::memory_order_relaxed);
    counterBaseline.store(0, std::memory_order_relaxed);
    sentCountBaseline.store(0, std::memory_order_relaxed);
    s_lastResetCalendarDayUtc.store(UINT32_MAX, std::memory_order_relaxed);
    portEXIT_CRITICAL(&s_heartDisplayMux);
}

void counterResetValuesRam() {
    counterResetAtomics();
    const unsigned long t = millis();
    heartDebounceLock();
    s_rxCounter.resetCommittedAndTimestamps(t);
    s_txCounter.resetCommittedAndTimestamps(t);
    heartDebounceUnlock();
    sseMarkDirty(kSseChaya);
}
} // namespace

void counterResetRamAfterFactoryClear() {
    counterResetValuesRam();
    app_configResetRamAfterFactoryClear();
}
