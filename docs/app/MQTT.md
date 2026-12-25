# MQTT

[← App](README.md) · [Docs hub](../README.md)

Broker session, TLS, reconnect backoff, LWT. See the [MQTT topic and command reference](MQTT_COMMANDS.md) for payloads and Mosquitto examples, or [HEARTS.md](HEARTS.md) for the send flow.
Code: [`src/mqtt/`](../../src/mqtt/).

## Session

| Field | Value |
| --- | --- |
| Client ID | `Chaya2MQTT-<deviceId>` |
| Default port | **8883** (TLS) |
| Keepalive | 60 s |
| Auto-reconnect (IDF) | **off** — firmware drives reconnect in `mqttLoop` |
| LWT | `chaya2mqtt/<deviceId>/lwt`, retain, QoS 1, payload `offline` |

TLS uses the embedded public CA bundle — [TLS.md](TLS.md). No user CA upload.

## Connect prechecks

Connect attempts only when: broker host set, STA up, link “stable”, **NTP synced**
(`utc ≥ 1700000000`). Otherwise defer ([`mqtt_reconnect.cpp`](../../src/mqtt/mqtt_reconnect.cpp)).

| Defer reason | Typical wait |
| --- | --- |
| No broker | 60 s |
| Wi‑Fi down | 20 s |
| NTP not ready | 2 s |
| Failure backoff | 30 s → double up to 60 s (90 s floor if Wi‑Fi suspect during TLS) |

```mermaid
flowchart TD
  loop[mqttLoop] --> ready{broker_STA_stable_NTP}
  ready -->|no| defer[backoff_defer]
  ready -->|yes| connect[esp_mqtt_client_reconnect]
  connect -->|ok| sub[subscribe_partner_plus_own]
  connect -->|fail| failBackoff[failure_backoff]
```

## After CONNECT

Subscribe partner topic; if publish topic ≠ partner, also subscribe own publish
topic (multi-board TX sync). See [IDENTITY.md](IDENTITY.md).

Heart send / receive: [HEARTS.md](HEARTS.md). Config NVS: [NVS.md](NVS.md).

## Related

- Pairing UI / SoftAP: [SETUP.md](SETUP.md)
- Runtime owner: [README.md](README.md) (`network` task)
