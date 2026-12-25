#pragma once

#include "constants.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>

struct HeartDay {
    uint32_t day{};
    uint32_t rx{};
    uint32_t tx{};
};

// Keep the full streak independently of the seven visible days.
struct HeartHistory {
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

    bool selectPair(const char *local, const char *remote) {
        if (strncmp(own, local, sizeof(own)) == 0 && strncmp(partner, remote, sizeof(partner)) == 0)
            return false;
        *this = {};
        memcpy(own, local, strnlen(local, sizeof(own) - 1));
        memcpy(partner, remote, strnlen(remote, sizeof(partner) - 1));
        return true;
    }

    auto streak(uint32_t today) const -> uint32_t { return today >= lastMutualDay && today - lastMutualDay <= 1U ? run : 0U; }

    bool observeDay(uint32_t day) {
        if (!day || !partner[0])
            return false;
        auto &slot = days[day % days.size()];
        if (slot.day >= day)
            return false;
        slot = {day, 0, 0};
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
    }

  private:
    void record(bool received, uint32_t utc) {
        if (!utc)
            return;
        const uint32_t day = utc / 86400U;
        observeDay(day);
        auto &slot = days[day % days.size()];
        if (slot.day != day)
            return;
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
