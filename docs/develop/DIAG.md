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

## Related

- `make monitor`: [MAKE.md](MAKE.md)
- Runtime tasks: [../app/README.md](../app/README.md)
