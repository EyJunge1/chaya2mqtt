# MQTT topic and command reference

[App](README.md) · [Session and TLS](MQTT.md) · [Pairing IDs](IDENTITY.md)

The firmware exchanges **state**, not commands. It publishes absolute heart counters and board presence. There is no MQTT `send`, `reset` or `get` command. To send a heart, use the board button or dashboard.

## Topics from one board's perspective

Use six lowercase hexadecimal digits per ID. The effective pairing ID defaults to the device ID. Topic names are case-sensitive.

| Topic | Operation | Payload | QoS | Retain on publish |
| --- | --- | --- | --- | --- |
| `chaya2mqtt/<pairingId>` | Publish on send; subscribe for shared TX | Absolute sent count, e.g. `42` | 1 | Yes |
| `chaya2mqtt/<partnerId>` | Subscribe for RX | Partner's absolute sent count | 1 | Yes |
| `chaya2mqtt/<deviceId>/lwt` | Publish on connect | `online` | 1 | Yes |
| `chaya2mqtt/<deviceId>/lwt` | Broker publishes Last Will after unexpected disconnect | `offline` | 1 | Yes |

Without a partner the board can announce presence but does not send or subscribe to hearts. Identical heart topics are subscribed only once. Boards sharing a pairing ID have separate LWT topics. Presence is the last announcement, not proof of current reachability: a graceful disconnect does not trigger a Last Will.

## Counter rules

- Payload: 1–10 ASCII digits, range `0` through `2147483647`. No spaces, newline, sign, JSON or quotes. Invalid payloads are ignored.
- Sending from count `41` publishes `42`. The sender applies the increment after broker PUBACK, not an acknowledgement from the partner. At the maximum it cannot increment again.
- Partner topic: a different value replaces the raw RX count, **even if lower**. Publishing `1` does not mean “add one”. Repeating the same value does not add a heart.
- Own topic: higher counts can advance TX on another board sharing the pairing ID. The in-flight self-echo is ignored. This is not an atomic increment across simultaneous publishers.
- A retained replay restores the last state, not the individual events or their timestamps. Display resets change local baselines, not the wire payload. See [Hearts](HEARTS.md) and [NVS](NVS.md).

## Example: observe two boards with Mosquitto

A uses pairing ID `a1b2c3`, B uses `d4e5f6`. Each sets the other's pairing ID as its partner. Here pairing IDs equal device IDs. Replace the example broker, CA path and IDs; configure broker credentials privately. Use a client ID distinct from both boards.

```sh
mosquitto_sub -h mqtt.example.org -p 8883 --cafile /path/to/ca.pem -q 1 -v \
  -t chaya2mqtt/a1b2c3 -t chaya2mqtt/d4e5f6 \
  -t chaya2mqtt/a1b2c3/lwt -t chaya2mqtt/d4e5f6/lwt
```

A subscriber may immediately receive retained values. Press A's button once. If its previous raw TX was `41`, expect `chaya2mqtt/a1b2c3 42`. B reads that same topic as RX. B replies on `chaya2mqtt/d4e5f6`.

### Publish a test value (isolated test broker only)

```sh
mosquitto_pub -h mqtt.example.org -p 8883 --cafile /path/to/ca.pem \
  -q 1 -r -t chaya2mqtt/a1b2c3 -m 42
```

This **overwrites retained state** and can change counters on subscribed boards. Never use a production pairing ID for this test. Restrict publish permissions to the intended sender(s) and their own presence topics.

## Not implemented

Device `info`, application-level `ping`/`pong`, monthly or yearly `stats` and history `sync/request` or `sync/response` are proposals only. MQTT keepalive is handled by the client and broker, not by an application topic.

Sources: [topics](../../src/mqtt/pairing.hpp), [parser](../../src/mqtt/counter_payload.hpp), [publish](../../src/mqtt/mqtt_publish.cpp), [subscriptions](../../src/mqtt/mqtt_events.cpp), [Last Will](../../src/mqtt/mqtt_client.cpp), [counters](../../src/heart/counter.cpp).
