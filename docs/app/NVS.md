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
| `baseBlob` | Display baselines for periodic and cap resets |
| `historyV1` | Pair identities, raw checkpoints, combined total, last receipt, current and best streak, seven UTC day slots |

Home statistics start with the stored absolute RX and TX counts on upgrade; there is no retrospective daily history. Changing either pairing ID clears the statistics. A factory reset removes the whole namespace. Like the counters, history writes are debounced for 30 seconds and flushed on orderly shutdown.

A mutual day requires at least one sent and one received heart. Today's unfinished day does not break yesterday's streak. Only live increments observed with a synchronized clock populate day slots. Missing days stay unknown. Retained MQTT snapshots can reconcile the total against a known checkpoint, but never create dated activity or refresh the last receipt. The first retained value for a new pairing establishes its baseline.

Wipe: [FACTORY_RESET.md](FACTORY_RESET.md). Identity: [IDENTITY.md](IDENTITY.md).
