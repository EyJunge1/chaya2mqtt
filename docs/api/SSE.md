# SSE `/events`

[← API](README.md) · [Docs hub](../README.md)

Live dashboard feed. Schemas: [asyncapi.yaml](asyncapi.yaml).
Implementation: [`src/web/events.cpp`](../../src/web/events.cpp), dirty bits in
[`src/async/sse_dirty.hpp`](../../src/async/sse_dirty.hpp).

## Clients

| Limit | Value |
| --- | --- |
| Max clients | **6** |
| Keepalive | **8 s** (wifi+device snapshot if idle) |
| Path | `GET /events` |

Connect gated by client count; Host middleware still applies.

## Event names

| Event | Typical producers |
| --- | --- |
| `chaya` | Heart counters |
| `wifi` | STA/AP status |
| `mqtt` | Broker / pairing state |
| `ota` | Check / install progress |
| `device` | Battery, identity, mode |

## Dirty-bit pipeline

Producers call `sseMarkDirty`; `webEventsTick` (app task) consumes and gathers JSON.

| SoftAP | STA |
| --- | --- |
| Only `wifi` + `device` masked through | All domains |

```mermaid
flowchart LR
  wifi[wifi_mqtt_ota_battery] -->|sseMarkDirty| bits[dirty_bits]
  bits --> tick[webEventsTick]
  tick --> mask{ap_mode}
  mask -->|yes| wd[wifi_device_only]
  mask -->|no| all[all_domains]
  wd --> clients[SSE_clients]
  all --> clients
```

## Related

- REST: [openapi.yaml](openapi.yaml)
- Web UI: [../webui/README.md](../webui/README.md)
- App wiring: [../app/README.md](../app/README.md)
