#pragma once

#include "ota.hpp"

#include <ArduinoJson.h>

inline void otaFillAvailableJson(JsonObject obj, const char *version, const OtaBuildInfo &build) {
    obj["availableVersion"] = version;
    if (version[0] != '\0' && build.commit[0] != '\0' && build.commitDate[0] != '\0') {
        obj["availableCommit"] = build.commit;
        obj["availableCommitDate"] = build.commitDate;
    } else {
        obj.remove("availableCommit");
        obj.remove("availableCommitDate");
    }
}

void otaFillStatusJson(JsonObject obj);
void otaFillStatusJson(JsonObject obj, const OtaStatus &st);
