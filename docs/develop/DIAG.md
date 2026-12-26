# Diagnostics

[← Develop](README.md) · [Docs hub](../README.md)

Logs, task WDT, stack high-water. Serial only on debug builds —
[STRUCTURE.md](STRUCTURE.md)#logs.

## Task watchdog

Helpers: [`src/diag/task_watchdog.hpp`](../../src/diag/task_watchdog.hpp).

| Task | TWDT |
| --- | --- |
| `app`, `network`, `button`, `ota`, `audio` | Subscribed; reset in loop |
| `display` | **Not** subscribed (long EPD full refresh) |
| OTA flash work | Temporarily unsubscribes to avoid false trips |

MQTT client teardown has a ~30 s deadline then `esp_restart()` if stuck.

## Stack monitor

[`stack_monitor.hpp`](../../src/diag/stack_monitor.hpp): periodic high-water log
(debug INFO); release **WARN** if free stack &lt; 512 bytes.

## USB + HTTP soak (debug firmware)

Use the PlatformIO Python environment with pyserial. Close other serial monitors,
substitute the device IP and USB port, and keep the host awake. Opening USB can
reset the board. The command runs for 24 hours by default; `--seconds 180` runs
a short check. Use a fresh output filename for each run.

```sh
mkdir -p out
~/.platformio/penv/bin/python scripts/tools/soak.py 192.168.1.50 /dev/cu.usbmodem101 > out/soak.jsonl
```

Expect `api` samples about every 30 seconds and `internal` / `psram` heap
samples about once per minute. Compare free and largest blocks at similar load
**after** MQTT connects. The minimum alone cannot establish a leak. Separate
runs at reset events. A missing `finished` record means the run was interrupted;
check for long sample gaps as well. USB battery voltage does not measure current.

Use `python3 scripts/tools/soak_report.py out/soak.jsonl` for a snapshot, or
pass two log paths to show both runs side by side in the output. `--follow` on
one existing log writes an adjacent `*.report.json` every minute until the end
marker, USB disconnect or two minutes past the planned finish. It never opens USB.
`finished` only indicates duration and the final record; review gaps and events
separately. For online segments of at least 20 heap samples, deltas are the
last ten samples' median minus the first ten. Compare like workloads; even a
negative delta is not by itself evidence of a leak.

## Active soak workload

With the USB monitor already running, use a second terminal and the same log:

```sh
python3 scripts/tools/soak_activity.py 192.168.1.50 out/soak.jsonl > out/activity.jsonl
```

Needs Python 3.12+, `paho-mqtt` 2.x and Node with Playwright/Chromium installed
in `frontend/`. The default is read-only: five API reads every five minutes and
a desktop/mobile Chromium visit every 15 minutes. Browser writes (including
Wi-Fi scan requests) are blocked. The schedule uses the original log's planned
end, not a second 24-hour timer.

Add `--hearts` only for an unpaired **test** device with empty history, no
counter baselines and an isolated broker namespace. Configure `scripts/tools/.env`
as for `simulator.py`. This changes real RX/TX counters, drives the display and
may play sounds. The first exchange is immediate, then hourly. Do not edit the
pairing during a run. At the end or on SIGTERM the driver attempts to restore
empty IDs and remove matching retained test values. Verify `restored` and
`finished` in the activity log. After power loss or a cleanup error, compare
`activity-pair.json` next to the USB log with the device's current IDs before
manually restoring; never clear another pairing. The counters are not rolled back.

## Related

- `make monitor`: [MAKE.md](MAKE.md)
- Runtime tasks: [../app/README.md](../app/README.md)
