# Power & battery

[← App](README.md) · [Docs hub](../README.md)

Latch, ADC, soft-off deep sleep. Pins: [../hardware/README.md](../hardware/README.md).
Code: [`src/battery/`](../../src/battery/), [`src/button/`](../../src/button/).

## Always-on latch

GPIO **17** (`kBatControl`) is driven **HIGH** early in `setup`. On battery, user
must press **PWR** once; releasing without latch would cut LiPo power.

Normal run does **not** use light sleep (Web + MQTT stay responsive).

## Battery sense

GPIO **4** ADC divider; `VBAT ≈ VADC × 2`. Every 30 s the app averages the
positive samples from eight ADC reads. If all fail, the last good reading
remains valid for up to 60 s from its original timestamp. Without a valid
reading, the device API and SSE `device` send `batteryMv: 0, batteryPct: 0`;
the dashboard reports unavailable and E-Ink omits the icon. A measured 0%
still has positive millivolts.

Battery-protected routes return **503** below 10% or when unavailable
(`battery_unavailable`). OTA installation requires a fresh reading of at
least 20%, even if a cached reading is still valid.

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
