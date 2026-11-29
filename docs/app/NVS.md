# NVS

[← App](README.md) · [Docs hub](../README.md)

Flash key-value store. Namespaces and key names:
[`src/config/nvs_keys.hpp`](../../src/config/nvs_keys.hpp).

## Namespaces

| NS | Contents |
| --- | --- |
| `wifi` | STA + SoftAP (`cfg_v2`), `ap_pin`, recovery `rec_day` / `rec_rst` |
| `mqtt` | Broker + partner + pairing (`cfg_v2`; legacy `cfg_v1` still loads) |
| `cfg` | Device ID, UI, LED, E-Ink, audio, display view, OTA day/channel |
| `chaya` | Absolute RX/TX counters + `baseBlob` baselines |

## `cfg` keys

| Key | Role |
| --- | --- |
| `device_id` | 6-hex board ID |
| `ui_lang` / `ui_theme` | Admin UI |
| `led_en` | Header LED |
| `epd_dark` | E-Ink dark style |
| `disp_view` | Last display view |
| `snd_tx_en` / `snd_rx_en` / `snd_*_vol` / `snd_spk` | Audio |
| `snd_qB` / `snd_tB` | Quiet hours / custom tones |
| `upd_day` / `upd_chan` | OTA last-check day + `stable`/`beta` |
| `rstPeriod` | Counter reset period setting |

## `chaya` keys

| Key | Role |
| --- | --- |
| `counter` | Absolute RX |
| `sentCount` | Absolute TX |
| `baseBlob` | Baselines when UI hits `999+` cap |

Wipe: [FACTORY_RESET.md](FACTORY_RESET.md). Identity: [IDENTITY.md](IDENTITY.md).
