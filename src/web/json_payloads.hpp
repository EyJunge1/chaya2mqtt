#pragma once

#include "mqtt/config.hpp"
#include "wifi/wlan_config.hpp"

#include <ArduinoJson.h>

struct HeartSnapshot;

void fillWifiRuntimeFields(JsonObject obj, const char *ip, const char *gateway, const char *netmask, const char *dns1,
                           const char *dns2, int rssi);
void fillDeviceJson(JsonObject obj);
void fillWifiStatusJson(JsonObject obj);
void fillWifiStatusJson(JsonObject obj, bool connected, const char *ssid, const char *ip, const char *gateway,
                        const char *netmask, const char *dns1, const char *dns2, int rssi);
void fillSettingsJson(JsonObject obj);
void fillChayaJson(JsonObject obj, const HeartSnapshot &snap, bool connected, bool configured, bool paired);
void fillMqttStatusJson(JsonObject obj, bool connected);
void fillMqttConfigJson(JsonObject obj, const MqttConfig &cfg, bool applyPending, bool nvsOk);
void fillDeviceBatteryJson(JsonObject obj, int mv, int pct);
void fillWifiConfigJson(JsonObject obj, const WlanConfig &cfg);
