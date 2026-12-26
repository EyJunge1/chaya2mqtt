#pragma once

/** MQTT page/status line: connected only when a broker is configured (RC-WEB-16). */
inline auto mqttPageConn(bool configured, bool connected) -> bool { return configured && connected; }

struct SseBatteryCache {
    int mv = 0;
    int pct = 0;
    bool sent = false;

    [[nodiscard]] auto changed(int nextMv, int nextPct) const -> bool { return !sent || mv != nextMv || pct != nextPct; }
};
