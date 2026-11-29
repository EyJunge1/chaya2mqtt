# Structure

[← Develop](README.md) · [Docs hub](../README.md)

Firmware under [`src/`](../../src/) (domain folders, FreeRTOS tasks). Admin SPA in [`frontend/`](../../frontend/); browser installer in [`flasher/`](../../flasher/).

```
src/                 # firmware
  main.cpp           # setup; loop deletes itself
  async/             # queues, app task, lifecycle
  network/           # network task (Wi-Fi + MQTT owner)
  wifi/              # STA / SoftAP / scan / test
  mqtt/              # client, publish, pairing, config
  heart/             # absolute counters + NVS
  web/               # ESPAsyncWebServer, routes, SSE, embed
  display/           # E-Ink task + draw
  epd/               # JD79660 panel driver
  ota/               # GitHub check / flash / health
  button/            # BOOT + PWR
  audio/             # ES8311 tones
  battery/           # latch + ADC
  led/               # header LED patterns
  hw/                # pins, bus hold-offs
  config/            # NVS app config, version
  identity/          # 6-hex device ID
  diag/              # stack / WDT helpers
  util/              # log_tag, format helpers
frontend/            # Svelte 5 admin SPA
flasher/             # web installer (GitHub Pages)
docs/                # this tree; REST + SSE under api/
```

Browse: [`src/`](../../src/) · [`frontend/README.md`](../../frontend/README.md) · [`flasher/README.md`](../../flasher/README.md)

Runtime flows: [app/README.md](../app/README.md). Hardware: [hardware/README.md](../hardware/README.md).

## Logs

Debug builds (`esp32s3`, `CORE_DEBUG_LEVEL=4`) only: ESP-IDF `ESP_LOG*`
text on USB-CDC serial at 115200 (no file, no MQTT/Web tail).
Tags via `DEFINE_LOG_TAG` in [`src/util/log_tag.hpp`](../../src/util/log_tag.hpp).
Release (`esp32s3-release`) strips logs. At boot, IDF tags `wifi` /
`mqtt_client` are DEBUG; `esp-tls` / `transport_base` INFO.
Also: start/heap; Wi-Fi/STA/AP; MQTT connect/publish; OTA; admin/API/SSE;
display/audio/button/battery — never passwords or broker secrets.
View: `make monitor` (filters: exception decoder + time).
TWDT / stack: [DIAG.md](DIAG.md).
