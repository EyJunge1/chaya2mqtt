#pragma once

#include <cstdint>
#include <cstring>
#include <utility>

#include "util/net_validate.hpp"
#include "wifi/wlan_config.hpp"

struct PackedWifiConfigV2 {
    uint32_t magic;
    char ssid[kWifiSsidMaxLen];
    char pass[kWifiPassMaxLen];
    uint8_t mode;
    uint8_t ip[4];
    uint8_t gateway[4];
    uint8_t netmask[4];
    uint8_t dns1[4];
    uint8_t dns2[4];
    char ntp1[kWifiNtpHostMaxLen];
    char ntp2[kWifiNtpHostMaxLen];
};

inline void wlanPackOctetsOrZero(const char *dotted, uint8_t out[4]) {
    if (out == nullptr) {
        return;
    }
    if (dotted == nullptr || dotted[0] == '\0' || !parseIpv4Dotted(dotted, out)) {
        out[0] = out[1] = out[2] = out[3] = 0;
    }
}

inline void wlanPackCopyOctetsToStr(const uint8_t in[4], char *out, size_t outLen) {
    if (out == nullptr || outLen == 0U) {
        return;
    }
    if (in == nullptr || ipv4IsZero(in)) {
        out[0] = '\0';
        return;
    }
    formatIpv4Octets(in, out, outLen);
}

/** Pack validated config into cfg_v2 blob (caller must validate first). */
inline void wlanPackConfigV2(const WlanConfig &cfg, PackedWifiConfigV2 *out) {
    if (out == nullptr) {
        return;
    }
    std::memset(out, 0, sizeof(*out));
    out->magic = kWifiCfgPackedMagic;
    std::strncpy(out->ssid, cfg.ssid, sizeof(out->ssid) - 1U);
    std::strncpy(out->pass, cfg.pass, sizeof(out->pass) - 1U);
    out->mode = std::to_underlying(cfg.mode);
    if (cfg.mode == WlanIpMode::Static) {
        wlanPackOctetsOrZero(cfg.ip, out->ip);
        wlanPackOctetsOrZero(cfg.gateway, out->gateway);
        wlanPackOctetsOrZero(cfg.netmask, out->netmask);
    }
    wlanPackOctetsOrZero(cfg.dns1, out->dns1);
    wlanPackOctetsOrZero(cfg.dns2, out->dns2);
    std::strncpy(out->ntp1, cfg.ntp1, sizeof(out->ntp1) - 1U);
    std::strncpy(out->ntp2, cfg.ntp2, sizeof(out->ntp2) - 1U);
}

/**
 * Unpack cfg_v2 into WlanConfig.
 * Invalid static fields fall back to DHCP (same as firmware NVS path).
 * @return false when magic/SSID invalid.
 */
inline auto wlanUnpackConfigV2(const PackedWifiConfigV2 &pk, WlanConfig *cfg) -> bool {
    if (cfg == nullptr || pk.magic != kWifiCfgPackedMagic) {
        return false;
    }
    wlanConfigClear(cfg);
    if (pk.ssid[0] == '\0' || strnlen(pk.ssid, sizeof(pk.ssid)) >= sizeof(pk.ssid) ||
        strnlen(pk.pass, sizeof(pk.pass)) >= sizeof(pk.pass)) {
        return false;
    }
    wlanConfigCopyStr(cfg->ssid, sizeof(cfg->ssid), pk.ssid);
    wlanConfigCopyStr(cfg->pass, sizeof(cfg->pass), pk.pass);
    cfg->mode = (pk.mode == std::to_underlying(WlanIpMode::Static)) ? WlanIpMode::Static : WlanIpMode::Dhcp;
    wlanPackCopyOctetsToStr(pk.ip, cfg->ip, sizeof(cfg->ip));
    wlanPackCopyOctetsToStr(pk.gateway, cfg->gateway, sizeof(cfg->gateway));
    wlanPackCopyOctetsToStr(pk.netmask, cfg->netmask, sizeof(cfg->netmask));
    wlanPackCopyOctetsToStr(pk.dns1, cfg->dns1, sizeof(cfg->dns1));
    wlanPackCopyOctetsToStr(pk.dns2, cfg->dns2, sizeof(cfg->dns2));
    // A corrupt optional time server must not invalidate an otherwise valid static network.
    if (strnlen(pk.ntp1, sizeof(pk.ntp1)) < sizeof(pk.ntp1) && ntpHostSyntaxOk(pk.ntp1, sizeof(pk.ntp1))) {
        wlanConfigCopyStr(cfg->ntp1, sizeof(cfg->ntp1), pk.ntp1);
    }
    if (strnlen(pk.ntp2, sizeof(pk.ntp2)) < sizeof(pk.ntp2) && ntpHostSyntaxOk(pk.ntp2, sizeof(pk.ntp2))) {
        wlanConfigCopyStr(cfg->ntp2, sizeof(cfg->ntp2), pk.ntp2);
    }
    if (wlanConfigValidate(cfg) != nullptr && cfg->mode == WlanIpMode::Static) {
        cfg->mode = WlanIpMode::Dhcp;
        cfg->ip[0] = cfg->gateway[0] = cfg->netmask[0] = '\0';
    }
    return cfg->ssid[0] != '\0';
}
