#pragma once

#include "constants.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <string_view>

struct HeartDay {
    uint32_t day{};
    uint32_t rx{};
    uint32_t tx{};
};

// Keep the full streak independently of the seven visible days.
struct HeartHistoryV1 {
    std::array<HeartDay, 7> days{};
    uint32_t total{};
    uint32_t rawRx{UINT32_MAX};
    uint32_t rawTx{UINT32_MAX};
    uint32_t lastRx{};
    uint32_t lastMutualDay{};
    uint32_t run{};
    uint32_t best{};
    char partner[kDeviceIdBufLen]{};
    char own[kDeviceIdBufLen]{};
};
static_assert(sizeof(HeartHistoryV1) == 128);

struct HeartMonth {
    uint32_t total{}; // Zero means no snapshot, since tracking starts at the first dated heart.
    uint32_t activity{};
};

struct HeartHistory : HeartHistoryV1 {
    std::array<HeartMonth, 120> months{};
    uint32_t latestMonth{}; // Zero-based UTC months since January 1970.
    uint32_t monthCount{};

    [[nodiscard]] static auto monthOf(uint32_t day) -> uint32_t {
        using namespace std::chrono;
        const year_month_day date{sys_days{std::chrono::days{day}}};
        return static_cast<uint32_t>(static_cast<int>(date.year()) - 1970) * 12U + static_cast<unsigned>(date.month()) - 1U;
    }

    auto selectPair(const char *local, const char *remote) -> bool {
        if (strncmp(own, local, sizeof(own)) == 0 && strncmp(partner, remote, sizeof(partner)) == 0)
            return false;
        *this = {};
        std::string_view{local}.copy(own, sizeof(own) - 1);
        std::string_view{remote}.copy(partner, sizeof(partner) - 1);
        return true;
    }

    [[nodiscard]] auto streak(uint32_t today) const -> uint32_t {
        return today >= lastMutualDay && today - lastMutualDay <= 1U ? run : 0U;
    }

    auto observeDay(uint32_t day) -> bool {
        if (!day || !partner[0])
            return false;
        auto &slot = days[day % days.size()];
        if (slot.day >= day)
            return false;
        slot = {day, 0, 0};
        if (monthCount)
            snapshotMonth(day, false);
        return true;
    }

    // A retained counter can restore missed increments but cannot date them.
    // The first retained value after pairing belongs to an unknown prior interval.
    void update(bool received, uint32_t value, uint32_t utc, bool retained) {
        if (!partner[0])
            return;
        auto &raw = received ? rawRx : rawTx;
        const uint32_t previous = raw;
        raw = value;
        if (previous != UINT32_MAX && value <= previous)
            return;
        const uint32_t increase = previous == UINT32_MAX ? (retained ? 0U : 1U) : value - previous;
        total += std::min(increase, UINT32_MAX - total);
        if (!retained)
            record(received, utc);
        else if (utc && monthCount)
            snapshotMonth(utc / 86400U, false);
    }

  private:
    void snapshotMonth(uint32_t day, bool live) {
        const uint32_t month = monthOf(day);
        if (month < latestMonth)
            return;
        constexpr uint32_t capacity = 120U;
        const uint32_t advance = monthCount ? std::min(month - latestMonth, capacity) : 1U;
        for (uint32_t i = 0; i < advance; ++i)
            months[(month - i) % capacity] = {};
        monthCount = std::min(monthCount + advance, capacity);
        latestMonth = month;
        auto &slot = months[month % capacity];
        slot.total = total;
        if (live && slot.activity < UINT32_MAX)
            ++slot.activity;
    }

    void record(bool received, uint32_t utc) {
        if (!utc)
            return;
        const uint32_t day = utc / 86400U;
        observeDay(day);
        auto &slot = days[day % days.size()];
        if (slot.day != day)
            return;
        snapshotMonth(day, true);
        if (received) {
            ++slot.rx;
            lastRx = utc;
        } else {
            ++slot.tx;
        }
        if (slot.rx && slot.tx && day > lastMutualDay) {
            run = day == lastMutualDay + 1U ? run + 1U : 1U;
            lastMutualDay = day;
            if (run > best)
                best = run;
        }
    }
};
