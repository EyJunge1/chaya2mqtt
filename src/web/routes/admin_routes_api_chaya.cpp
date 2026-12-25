#include <Arduino.h>

#include "admin_routes_api_internal.hpp"

#include "heart/counter.hpp"
#include "mqtt/mqtt.hpp"

#include <ESPAsyncWebServer.h>

void fillChayaJson(JsonObject obj, const HeartSnapshot &snap, bool connected, bool configured, bool paired) {
    obj["rx"] = snap.rx;
    obj["tx"] = snap.tx;
    const auto &history = snap.history;
    auto stats = obj["stats"].to<JsonObject>();
    stats["total"] = history.total;
    stats["day"] = snap.today;
    stats["lastRx"] = history.lastRx;
    stats["streak"] = history.streak(snap.today);
    stats["best"] = history.best;
    auto days = stats["days"].to<JsonArray>();
    for (uint32_t i = 0; i < 7U; ++i) {
        const uint32_t day = snap.today ? snap.today - 6U + i : 0U;
        const auto &slot = history.days[day % history.days.size()];
        if (!day || slot.day != day) {
            days.add(nullptr);
        } else {
            auto counts = days.add<JsonArray>();
            counts.add(slot.rx);
            counts.add(slot.tx);
        }
    }
    obj["connected"] = connected;
    obj["configured"] = configured;
    obj["paired"] = paired;
}

void handleApiChayaSendPost(AsyncWebServerRequest *req, JsonVariant &json) {
    if (!adminJsonRequireObject(req, json)) {
        return;
    }
    switch (chayaRequestSend()) {
    case ChayaSendResult::Started:
        sendOkQueued(req, 202, true);
        return;
    case ChayaSendResult::Busy:
        sendErr(req, 503, "busy");
        return;
    case ChayaSendResult::Unavailable:
        sendErr(req, 503, "unavailable");
        return;
    }
    sendErr(req, 503, "unavailable");
}

void adminRoutesRegisterApiChaya(AsyncWebServer &ws) {
    adminAddJsonPost(ws, "/api/chaya/send", handleApiChayaSendPost, ApiGuard::Sta);
}
