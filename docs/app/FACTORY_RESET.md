# Factory reset

[← App](README.md) · [Docs hub](../README.md)

Wipes device settings and returns to SoftAP. Not the same as USB erase or OTA.

## How

**Settings → Device → Factory reset** → `POST /api/factory-reset` (STA + Host
guard) → `NetCmd::FactoryResetRequested` on the **network** task.

```mermaid
flowchart TD
  ui[POST_api_factory_reset] --> net[network_task]
  net --> claim[systemShutdownTryClaim]
  claim --> idle[wait_EPD_idle]
  idle --> http[webServer_end]
  http --> wipe[erase_wifi_mqtt_cfg_chaya]
  wipe -->|fail| full[nvs_flash_erase]
  wipe --> reboot[restart_SoftAP]
  full --> reboot
```

Also: heart NVS writes suspended for the wipe; abort path can restart HTTP.

## What is erased

NVS namespaces `wifi`, `mqtt`, `cfg`, `chaya` — see [NVS.md](NVS.md).
New `device_id` after wipe → new hostname / MQTT client / LWT ([IDENTITY.md](IDENTITY.md)).

## vs other wipes

| Action | Scope |
| --- | --- |
| Factory reset | NVS namespaces above → SoftAP |
| `make upload-erase` / web flasher erase | Entire flash (bootloader + app + NVS) |
| OTA | Next app slot only (`firmware.bin`) |

No hardware gesture for factory reset. Soft-off is power only ([POWER.md](POWER.md)).

## Related

- Setup after wipe: [SETUP.md](SETUP.md)
- Flash tools: [../develop/FLASH.md](../develop/FLASH.md)
