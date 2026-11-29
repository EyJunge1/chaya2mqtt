# Power & battery

[← App](README.md) · [Docs hub](../README.md)

Latch, ADC, soft-off deep sleep. Pins: [../hardware/README.md](../hardware/README.md).
Code: [`src/battery/`](../../src/battery/), [`src/button/`](../../src/button/).

## Always-on latch

GPIO **17** (`kBatControl`) is driven **HIGH** early in `setup`. On battery, user
must press **PWR** once; releasing without latch would cut LiPo power.

Normal run does **not** use light sleep (Web + MQTT stay responsive).

## Battery sense

GPIO **4** ADC divider; `VBAT ≈ VADC × 2`. `batteryPoll` (app task) feeds SSE
`device`. Critical low: settings reboot / factory APIs return **503**.

## Soft-off

PWR long-press ≥ **2 s** arms soft-off (LED ack); action runs on **release**
after ~300 ms settle (timeout 15 s). Blocked during OTA / factory wipe.

```mermaid
sequenceDiagram
  participant Pwr as PWR_GPIO18
  participant Btn as button_task
  participant Disp as display_task
  participant Bat as battery

  Pwr->>Btn: hold_ge_2s
  Btn->>Btn: SoftOff_LED_ack
  Pwr->>Btn: release_settled
  Btn->>Disp: PowerOff_frame
  Btn->>Bat: flush_counters_deep_sleep
  Bat->>Bat: EXT1_wake_on_PWR
```

Wake: EXT1 on PWR. Then latch again and boot normally.

## Related

- Button / LED UX: [UX.md](UX.md)
- Display PowerOff view: [DISPLAY.md](DISPLAY.md)
