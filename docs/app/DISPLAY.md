# Display (E-Ink)

[← App](README.md) · [Docs hub](../README.md)

JD79660 4-color panel; **only** the `display` task touches SPI/EPD.
Code: [`src/display/`](../../src/display/), [`src/epd/`](../../src/epd/).

## Views

Persisted as `cfg/disp_view` ([`view_state.hpp`](../../src/display/view_state.hpp)).

| View | Meaning |
| --- | --- |
| `Heart` | Heart + RX/TX deltas, with or without a partner |
| `HeartCrack` | Offline / link broken heart |
| `SetupQr` | SoftAP WIFI QR splash |
| `ProductTitle` | Waiting for broker configuration |
| `PowerOff` | Soft-off farewell frame |
| `Unknown` | Unset / force refresh |

`cfg/epd_dark` toggles dark E-Ink styling.

## Content gate

STA mode with a configured broker enables the counters independently of pairing.
After five minutes of continuous Wi-Fi or MQTT loss the heart changes to `HeartCrack`.
SoftAP and missing broker configuration block heart content.
Modes: Content / BootIfChanged / PowerOffWait
([`display.hpp`](../../src/display/display.hpp)).

## Task behaviour

- Queue `DisplayMsg` — heart updates coalesce; min interval between refreshes.
- Battery icon from `app` task polls.
- **No task WDT** on `display` (full refresh can block longer than TWDT).

```mermaid
flowchart TD
  prod[button_mqtt_app] --> q[DisplayMsg_queue]
  q --> task[display_task]
  task --> gate{content_allowed}
  gate -->|no| setup[SetupQr_or_ProductTitle]
  gate -->|yes| view[Heart_or_HeartCrack]
  task --> spi[JD79660_SPI]
```

## Related

- Pins / panel: [../hardware/README.md](../hardware/README.md)
- Soft-off sequence: [POWER.md](POWER.md)
- Wi‑Fi TX during refresh: [WIFI.md](WIFI.md)
