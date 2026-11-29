# OTA

[← App](README.md) · [Docs hub](../README.md)

GitHub Releases over HTTPS + SHA-512 sidecar; Arduino `HTTPUpdate` into the next OTA slot. Isolated `ota` task ([`src/ota/`](../../src/ota/)).

## Artifacts

| File | Use |
| --- | --- |
| `firmware.factory.bin` | USB / web flasher (bootloader + partitions + app) |
| `firmware.bin` | **OTA only** |
| `firmware.sha512` / `firmware.factory.sha512` | Sidecars |

## Behaviour

| Path | Detail |
| --- | --- |
| Daily check | STA + NTP, once per UTC day, channel `stable` / `beta` in NVS `cfg` — **check only**, no auto-install |
| Manual | Admin `/update` → queue check or install via REST |
| Health | After flash, image stays pending until ~30 s stable STA (`otaTryMarkValidAfterHealthCheck`) |
| Brick | [Web flasher](https://eyjunge1.github.io/chaya2mqtt/) or `make upload-erase` |

Channel `dev` skips the daily GitHub check.

```mermaid
flowchart TD
  wake[otaTaskWake] --> loop[otaLoop]
  loop --> install{install_queued}
  install -->|yes| flash[HTTPUpdate_firmware_bin]
  flash --> reboot[reboot_pending_slot]
  reboot --> health[STA_stable_about_30s]
  health --> valid[mark_image_valid]
  install -->|no| check{daily_or_manual_check}
  check -->|yes| gh[GitHub_releases_API]
  gh --> ui[SSE_ota_status]
```

TLS for GitHub / image download: [TLS.md](TLS.md). USB vs OTA: [../develop/FLASH.md](../develop/FLASH.md).

## Related

- Release tags / CI: [../github/RELEASE.md](../github/RELEASE.md)
- Make / flash: [../develop/MAKE.md](../develop/MAKE.md)
- Runtime task: [README.md](README.md)
