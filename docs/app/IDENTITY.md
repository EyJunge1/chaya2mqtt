# Identity & multi-board

[← App](README.md) · [Docs hub](../README.md)

Device ID ≠ pairing ID ≠ hostname. Code: [`src/identity/`](../../src/identity/),
[`src/mqtt/pairing.hpp`](../../src/mqtt/pairing.hpp).

## IDs

| ID | Where | Role |
| --- | --- | --- |
| **Device ID** | `cfg/device_id` (6 hex, random at first boot) | Hostname, MQTT client ID, LWT topic, unique board |
| **Pairing ID** | MQTT config (optional) | Publish heart topic; empty → use device ID |
| **Partner ID** | MQTT config | Subscribe heart topic |

STA hostname: `chaya2mqtt-<deviceId>.local`. SoftAP hostname: `chaya2mqtt`.

Factory wipe / flash erase → new device ID → new client ID and LWT.

## Topics

| Topic | Derived from |
| --- | --- |
| Publish | `chaya2mqtt/<pairingId or deviceId>` |
| Subscribe | `chaya2mqtt/<partnerId>` |
| LWT | `chaya2mqtt/<deviceId>/lwt` (**always** device ID) |

## Home + office (same person)

Extra boards reuse the **same pairing ID + partner ID**. Each board keeps its
own device ID (hostname / LWT). All subscribe to the shared publish topic so TX
counters stay in sync (`handleOwnCounterPayload`).

```mermaid
flowchart LR
  home[home_deviceA] -->|pub_pairingId| topic[chaya2mqtt_pairingId]
  office[office_deviceB] -->|pub_same_pairingId| topic
  topic --> partner[partner_device]
  topic -->|own_sub_TX_sync| home
  topic -->|own_sub_TX_sync| office
  home -->|lwt_deviceA| lwtA[chaya2mqtt_deviceA_lwt]
  office -->|lwt_deviceB| lwtB[chaya2mqtt_deviceB_lwt]
```

## Related

- Pairing steps: [SETUP.md](SETUP.md)
- Heart payload: [HEARTS.md](HEARTS.md)
- MQTT session: [MQTT.md](MQTT.md)
