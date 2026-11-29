# Physical UX

[← App](README.md) · [Docs hub](../README.md)

BOOT, PWR, header LED, optional speaker. Settings live in NVS `cfg`
([NVS.md](NVS.md)).

## Buttons

| Input | Action |
| --- | --- |
| BOOT (GPIO 0) | Heart send → `chayaRequestSend` ([HEARTS.md](HEARTS.md)) |
| PWR hold ≥ 2 s | Soft-off arm + LED; release → power off ([POWER.md](POWER.md)) |
| PWR short | No factory reset (factory is web-only) |

## Header LED

Active-low GPIO 3. Presets ([`led_config.hpp`](../../src/led/led_config.hpp)):

| Preset | Pattern |
| --- | --- |
| Boot | 3 × 200 ms |
| WifiUp | 2 × 80 ms |
| MqttUp | 1 × 150 ms |
| LinkDown | 4 × 50 ms |
| SoftOff armed | 3 × 60 ms |
| Heart send | MQTT TX sequence + refresh pulse |

`cfg/led_en` can disable status LED.

## Audio

Optional ES8311 ([`src/audio/`](../../src/audio/)). Rail off when idle (`PA_EN`).

| NVS | Role |
| --- | --- |
| `snd_tx_en` / `snd_rx_en` | Play on send / receive |
| `snd_tx_vol` / `snd_rx_vol` | Volumes |
| `snd_spk` | Speaker present / enable |
| `snd_qB` | Quiet-hours blob |
| `snd_tB` | Custom tone blob |

## Related

- Hardware pins: [../hardware/README.md](../hardware/README.md)
- Soft-off details: [POWER.md](POWER.md)
