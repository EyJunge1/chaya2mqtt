# Hardware

[← Docs hub](../README.md)

Target board: [Waveshare ESP32-S3-ePaper-1.54G](https://docs.waveshare.com/ESP32-S3-ePaper-1.54G) (SKU **34586**).
Pin map: [`src/hw/pins_esp32_waveshare.hpp`](../../src/hw/pins_esp32_waveshare.hpp) (alias [`pins.hpp`](../../src/hw/pins.hpp)).

## 3D-printable case

[Open the Chaya2MQTT snap-fit case and print profile on MakerWorld](https://makerworld.com/de/models/3505578-waveshare-esp32-s3-epaper-1-54-case-chaya2mqtt#profileId-4005122). The case has battery-powered and USB-only variants.

> [!IMPORTANT]
> Remove the rear SPI header and the speaker before assembling the case.

## Pins (summary)

| Role | GPIO | Notes |
| --- | --- | --- |
| BOOT / Key1 | 0 | Active-low; heart send |
| Header LED | 3 | Active-low |
| Battery ADC | 4 | Divider; VBAT = VADC × 2 |
| BAT latch | 17 | Drive HIGH early or LiPo cuts on PWR release |
| PWR / BAT_KEY | 18 | Soft-off long press |
| EPD SPI | 11–13 | CS / SCK / MOSI (no MISO) |
| EPD ctrl | 6, 8–10 | PWR_EN, BUSY, RST, DC |
| I2C | 47 / 48 | Codec / sensors held as needed |
| I2S / PA | 14–16, 38, 42, 45–46 | ES8311 + amp; rail off when idle |
| SDIO TF | 39–41 | Never started; held LOW |

Touch / unused RTC INT lines are held off ([`src/hw/touch_hold.*`](../../src/hw/), [`pcf85063_hold`](../../src/hw/pcf85063_hold.cpp)).

## Subsystems

| Area | Code | Notes |
| --- | --- | --- |
| E-Ink | [`src/epd/`](../../src/epd/), [`src/display/`](../../src/display/) | JD79660 4-color; `display` task exclusive SPI |
| Battery | [`src/battery/`](../../src/battery/) | Latch + ADC poll from `app` task |
| Button | [`src/button/`](../../src/button/) | BOOT send + PWR soft-off |
| Audio | [`src/audio/`](../../src/audio/) | Optional ES8311 Tx/Rx tones |
| LED | [`src/led/`](../../src/led/) | Patterns driven from button path |

## Related

- First setup / SoftAP: [../app/SETUP.md](../app/SETUP.md)
- Soft-off / battery: [../app/POWER.md](../app/POWER.md)
- BOOT / LED / audio: [../app/UX.md](../app/UX.md)
- E-Ink views: [../app/DISPLAY.md](../app/DISPLAY.md)
- Runtime tasks: [../app/README.md](../app/README.md)
- Product photos: [Device gallery](./gallery.md)
