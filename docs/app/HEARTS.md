# Hearts

[← App](README.md) · [Docs hub](../README.md)

Press BOOT on one board; a red heart (and optional tone) appears on the partner.
Payload is a **decimal absolute counter**, QoS **1**, **retained**. The panel
shows deltas (`raw − baseline`, max `999+`).

## Topics

Prefix `chaya2mqtt/` ([`src/mqtt/mqtt_config.hpp`](../../src/mqtt/mqtt_config.hpp)).

| Topic | Role |
| --- | --- |
| `chaya2mqtt/<pairingId or deviceId>` | Publish (TX); also subscribed when paired so extra own boards stay in sync |
| `chaya2mqtt/<partnerId>` | Subscribe (RX from partner) |
| `chaya2mqtt/<deviceId>/lwt` | Per-board LWT (unique device ID, not pairing ID) |

Sending requires a configured broker **and** a partner (`mqttCfgIsHeartReady`).
Without a partner, STA still shows the heart and counters when a broker is configured,
but the board does not subscribe to or send hearts.

## Send / receive

```mermaid
sequenceDiagram
  participant Btn as button_task
  participant Net as network_task
  participant Brk as MQTT_broker
  participant Peer as partner_board
  participant Disp as display_task

  Btn->>Net: chayaRequestSend
  Net->>Brk: publish_QoS1_retain_abs_counter
  Brk-->>Net: PUBACK
  Net->>Net: TX_counter_apply
  Brk->>Peer: retained_payload
  Peer->>Disp: RX_delta_plus_audio
```

- Send gates: not SoftAP, paired, not busy — [`src/mqtt/mqtt_publish.cpp`](../../src/mqtt/mqtt_publish.cpp).
- TX counter advances only after PUBACK.
- Own-topic updates move TX forward; self-echo after send is ignored ([`src/heart/`](../../src/heart/)).
- NVS namespace `chaya`: absolute counters + baselines.

## Related

- Pairing / multi-board: [IDENTITY.md](IDENTITY.md)
- MQTT session: [MQTT.md](MQTT.md)
- NVS counters: [NVS.md](NVS.md)
- Runtime tasks: [README.md](README.md)
