# Make

[← Develop](README.md) · [Docs hub](../README.md)

Public targets live in the root [`Makefile`](../../Makefile). Needs [PlatformIO](https://platformio.org/); if `pio` is missing use `~/.platformio/penv/bin/pio` (Makefile default).

## Targets

| Target | Purpose |
| --- | --- |
| `make check` | Full quality gate: frontend + flasher + firmware |
| `make check-frontend` | Lint, format, types, unit coverage, build, Playwright E2E |
| `make check-flasher` | Flasher lint/format/types/tests/build + site script + npm audit |
| `make check-firmware` | Native/asan tests, cppcheck, clang-tidy, format, size, release build |
| `make upload` | Build and flash **debug** (`ENV=esp32s3`); keep NVS |
| `make upload-erase` | Erase flash, then debug upload |
| `make monitor` | Serial monitor 115200 |
| `make dev` | Admin SPA Vite dev server |
| `make flasher` | Build local flasher site (`RELEASES_DIR=…` required) |
| `make clean` | Remove PIO / frontend / flasher / embed artifacts |

Pin the serial port: `UPLOAD_PORT=/dev/cu.usbmodem101 make upload`.

## PlatformIO envs

| Env | Use |
| --- | --- |
| `esp32s3-release` | Production (`-Os`, `CORE_DEBUG_LEVEL=0`, no logs) — default `pio run` |
| `esp32s3` | Dev (`CORE_DEBUG_LEVEL=4`) — default `make upload` / `monitor` |

8 MB flash, dual OTA (`partitions_chaya_8mb.csv`).

```bash
pio run                   # release
pio run -e esp32s3        # debug
make upload
make monitor
```

Or flash in Chrome/Edge: [web flasher](https://eyjunge1.github.io/chaya2mqtt/). Local flasher: [flasher/README.md](../../flasher/README.md).

## Related

- Layout & logs: [STRUCTURE.md](STRUCTURE.md)
- USB vs OTA: [FLASH.md](FLASH.md)
- Diagnostics: [DIAG.md](DIAG.md)
- OTA artifacts: [../app/OTA.md](../app/OTA.md)
- PR / CI: [../github/PR.md](../github/PR.md)
