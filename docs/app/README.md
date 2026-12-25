# App runtime

[← Docs hub](../README.md)

How Chaya2MQTT runs on device: FreeRTOS tasks, who owns Wi‑Fi/MQTT/display, and
how button / web / OTA fit together. Package layout stays in
[STRUCTURE.md](../develop/STRUCTURE.md); board pins in
[hardware/README.md](../hardware/README.md).

| Doc | Topic |
| --- | --- |
| [SETUP.md](SETUP.md) | SoftAP, pairing overview |
| [WIFI.md](WIFI.md) | STA / SoftAP / recovery / captive |
| [MQTT.md](MQTT.md) | Session, reconnect, backoff |
| [MQTT_COMMANDS.md](MQTT_COMMANDS.md) | Topics, payloads and Mosquitto examples |
| [HEARTS.md](HEARTS.md) | Send / receive, topics, counters |
| [IDENTITY.md](IDENTITY.md) | Device vs pairing ID, multi-board |
| [DISPLAY.md](DISPLAY.md) | E-Ink views |
| [POWER.md](POWER.md) | Battery, soft-off |
| [UX.md](UX.md) | BOOT, LED, audio |
| [OTA.md](OTA.md) | Daily check, install, health window |
| [NVS.md](NVS.md) | Namespaces and keys |
| [TLS.md](TLS.md) | Embedded CA bundle |
| [FACTORY_RESET.md](FACTORY_RESET.md) | Wipe vs flash erase |
| [SECURITY.md](SECURITY.md) | Host allowlist, credentials |

## Tasks

| Task | Prio (typ.) | Role |
| --- | --- | --- |
| `network` | 5 | Sole owner of `wlanLoop` / `mqttLoop` + `NetCmd` queue |
| `button` | 8 | BOOT + PWR debounce; `chayaRequestSend` |
| `app` | 4 | Deferred HTTP, SSE tick, link→E-Ink, battery, OTA health gate |
| `ota` | 4 | Isolated stack for GitHub check / flash |
| `display` | 3 | Exclusive SPI / EPD owner (`DisplayMsg` queue) |
| `audio` | 3 | ES8311 Tx/Rx tones |

Plus ESP-IDF `esp_mqtt_client` internal task. LED patterns run from the button path ([`src/led/`](../../src/led/)).

## Startup wiring

```mermaid
flowchart TD
  main[main_setup] --> infra[asyncInfraInit]
  main --> display[display_task]
  main --> network[network_task]
  main --> button[button_task]
  main --> app[app_task]
  main --> ota[ota_task]
  main --> audio[audio_task]
  network --> wlan[wlanLoop]
  network --> mqtt[mqttLoop]
  button -->|chayaRequestSend| network
  app --> webAdmin[webAdminLoop_SSE]
  app --> linkUi[link_status_to_eink]
  ota --> github[GitHub_check_flash]
```

## Request path (UI → work)

```mermaid
sequenceDiagram
  participant UI as Web_UI_80
  participant Admin as web_admin
  participant App as app_task
  participant Net as network_task
  participant Hub as SSE_events

  UI->>Admin: REST_/api/...
  Admin->>App: deferred_handlers
  Admin->>Net: NetCmd_queue
  Net->>Net: wlan_mqtt_apply
  App->>Hub: SSE_/events
  Hub-->>UI: chaya_wifi_mqtt_ota_device
```

## Related

- Hearts / MQTT: [HEARTS.md](HEARTS.md)
- First setup / pairing: [SETUP.md](SETUP.md)
- Web routes & contracts: [../webui/README.md](../webui/README.md)
- Make / flash: [../develop/MAKE.md](../develop/MAKE.md)
