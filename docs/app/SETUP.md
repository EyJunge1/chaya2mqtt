# Setup & pairing

[← App](README.md) · [Docs hub](../README.md)

First boot and pairing overview. Deep dives: [WIFI.md](WIFI.md),
[IDENTITY.md](IDENTITY.md), [NVS.md](NVS.md), [FACTORY_RESET.md](FACTORY_RESET.md).

## First setup

1. Power on (on battery: press **PWR**; latch GPIO17 — [POWER.md](POWER.md)).
2. No Wi‑Fi yet → SoftAP **`Chaya2MQTT`** / `http://4.3.2.1` / WIFI QR on panel.
3. Enter Wi‑Fi; AP mode **tests** STA before save (`/wifi-testing`).
4. MQTT: broker (TLS **8883** default, public CA — [TLS.md](TLS.md)), pairing + partner IDs.
5. After STA: `http://chaya2mqtt-<deviceId>.local`.

Two devices can set up in parallel on the same SSID (isolated APs) — scan the QR
on the intended display. Details: [WIFI.md](WIFI.md).

```mermaid
flowchart TD
  boot[power_on] --> nvs{STA_creds_in_NVS}
  nvs -->|no| ap[SoftAP_Chaya2MQTT]
  ap --> test[wifi_test_while_AP]
  test -->|ok| save[save_STA_NVS]
  save --> sta[STA_GOT_IP]
  nvs -->|yes| sta
  sta --> mqtt[MQTT_pairing]
```

## Pairing

Same firmware version and broker; Wi‑Fi may differ. One person ↔ one person;
extra boards reuse the same two IDs — [IDENTITY.md](IDENTITY.md).

1. Open `/mqtt` on both first devices.
2. **Pairing ID** defaults to this device. **Partner ID** = other person's pairing ID.
3. Topics: [HEARTS.md](HEARTS.md). Unpair clears partner only.
4. Office board: same pairing + partner; unique device ID stays on the board.

No partner → broker may connect; the panel shows the heart and counters, but sending is disabled.

## Factory reset

Web UI only — [FACTORY_RESET.md](FACTORY_RESET.md). NVS keys: [NVS.md](NVS.md).

## Related

- MQTT session: [MQTT.md](MQTT.md)
- Web admin: [../webui/README.md](../webui/README.md)
