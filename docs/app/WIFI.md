# Wi‑Fi

[← App](README.md) · [Docs hub](../README.md)

STA, SoftAP setup, captive probes, link recovery, E-Ink TX backoff.
Code: [`src/wifi/`](../../src/wifi/).

## Modes

| Mode | When | Details |
| --- | --- | --- |
| SoftAP | No STA creds (or after factory reset) | SSID `Chaya2MQTT`, IP `4.3.2.1`, hostname `chaya2mqtt` |
| STA | Creds in NVS | mDNS `chaya2mqtt-<deviceId>.local` after GOT_IP |
| AP+STA | Wi‑Fi test during setup | Join target SSID while SoftAP stays up |

Captive OS probes (AP only) redirect to `http://4.3.2.1/` — see routes in
[`admin_routes_captive.cpp`](../../src/web/routes/admin_routes_captive.cpp)
(`/generate_204`, `/hotspot-detect.html`, `/ncsi.txt`, …; `/wpad.dat` → 404).

## Setup test

Before NVS commit, AP mode runs a STA join test (`/wifi-testing`). SoftAP PSK
is stored as `wifi/ap_pin` when set.

## Recovery (STA down)

[`wlan_recovery.hpp`](../../src/wifi/wlan_recovery.hpp): continuous link-down
escalation (skipped in SoftAP, without creds, or while OTA blocks radio).

| After continuous down | Action |
| --- | --- |
| ≥ 45 s | Forced reassoc (disconnect+begin), ≥ 30 s between tries |
| ≥ 10 min down **and** uptime ≥ 15 min | Controlled restart, max **3 / UTC day** (`wifi/rec_budget`) |
| Cap hit, invalid clock or budget read/write failure | Keep ForcedReassoc only |

The network task caches the budget for up to five minutes or until the UTC day changes.
Before restarting it rechecks and persists the reservation under the NVS lock.
Older firmware cannot see reservations made in `rec_budget` after a downgrade.

```mermaid
flowchart TD
  down[STA_link_down] --> grace{down_ge_45s}
  grace -->|no| wait[track_only]
  grace -->|yes| reassoc[ForcedReassoc]
  reassoc --> long{down_ge_10min_and_uptime_ge_15min}
  long -->|no| reassoc
  long -->|yes| cap{restarts_today_lt_3}
  cap -->|yes| restart[controlled_restart]
  cap -->|no| reassoc
```

## E-Ink coexistence

During panel refresh, TX power is lowered (`wlanBeginLowInterferenceForEpd`) so
the radio interferes less with the SPI display path.

## Related

- First setup: [SETUP.md](SETUP.md)
- Host allowlist / SoftAP SPA: [../webui/README.md](../webui/README.md)
- Identity / hostname: [IDENTITY.md](IDENTITY.md)
