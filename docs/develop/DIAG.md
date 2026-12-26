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

## Related

- `make monitor`: [MAKE.md](MAKE.md)
- Runtime tasks: [../app/README.md](../app/README.md)
